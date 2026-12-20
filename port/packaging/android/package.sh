#!/usr/bin/env bash
# Build a single arm64 ODST APK using only the JDK and Android SDK build tools.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
export TMPDIR="${TMPDIR:-$root/tmp/work/compiler-temp}"
mkdir -p "$TMPDIR"
release=${ODST_ANDROID_RELEASE:-${HALO3_ANDROID_RELEASE:-0}}
if [[ ${1:-} == --release ]]; then release=1; shift; fi
if [[ $# != 3 || ! $release =~ ^[01]$ ]]; then
  echo "Usage: $0 [--release] BUILD_DIR MIN_API LLVM_STRIP (ODST_ANDROID_RELEASE=0 or 1)" >&2
  exit 2
fi
build=$(cd "$1" && pwd)
minimum_api=$2
strip=$3
sdk=${ANDROID_HOME:?Set ANDROID_HOME to your Android SDK}
jdk=${JAVA_HOME:?Set JAVA_HOME to a JDK}
export PATH="$jdk/bin:$PATH"
tools=$sdk/build-tools/${ODST_ANDROID_BUILD_TOOLS:-${HALO3_ANDROID_BUILD_TOOLS:-35.0.0}}
target_api=${ODST_ANDROID_TARGET_API:-${HALO3_ANDROID_TARGET_API:-35}}
platform=$sdk/platforms/android-$target_api/android.jar
out=$build/apk
mkdir -p "$out"
stage=$(mktemp -d "$out/package.XXXXXXXX")
trap 'find "$stage" -depth -delete' EXIT
mkdir -p "$stage"/{assets,classes,dex,lib/arm64-v8a}
port_release_version=$(sed -n 's/^[[:space:]]*#define[[:space:]]\+PORT_RELEASE_VERSION[[:space:]]\+"\(v[0-9][^"]*\)".*/\1/p' "$root/port/sdk/include/port_release_notes.h" 2>/dev/null | head -n1 || true)
version=${ODST_VERSION:-}
if [[ -z $version && -s $root/VERSION ]]; then version=$(tr -d '\r\n' < "$root/VERSION"); fi
if [[ -z $version ]]; then
  version=$(git -C "$root" describe --tags --exact-match --match 'v[0-9]*.[0-9]*.[0-9]*' --match '[0-9]*.[0-9]*.[0-9]*' --exclude '*-*' 2>/dev/null || true)
fi
if [[ -z $version && -n $port_release_version ]]; then version=$port_release_version; fi
if [[ -z $version ]]; then
  version=$(git -C "$root" describe --tags --match 'v[0-9]*.[0-9]*.[0-9]*' --match '[0-9]*.[0-9]*.[0-9]*' --exclude '*-*' 2>/dev/null || echo "v0.1.0")
fi
if (( release )); then
  if [[ ! $version =~ ^v?[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?(-(alpha|beta|rc)(\.[0-9]+)*)?$ ]]; then
    echo "Invalid Android release version (must be clean semver vX.Y.Z, not a git hash): $version" >&2
    exit 1
  fi
  if [[ -n $port_release_version && ${ODST_ALLOW_VERSION_MISMATCH:-0} != 1 && $version != "$port_release_version" ]]; then
    echo "Android release version '$version' != PORT_RELEASE_VERSION '$port_release_version' (port/sdk/include/port_release_notes.h)" >&2
    exit 1
  fi
elif [[ ! $version =~ ^v?[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?(-(alpha|beta|rc)(\.[0-9]+)*)?(-[0-9]+-g[0-9a-fA-F]+)?$ ]]; then
  echo "Invalid Android release version: $version" >&2
  exit 1
fi
code=${ODST_ANDROID_VERSION_CODE:-}
if [[ -z $code ]]; then
  if [[ $(git -C "$root" rev-parse --is-shallow-repository 2>/dev/null) != false ]]; then
    echo "Set ODST_ANDROID_VERSION_CODE or build with full Git history." >&2
    exit 1
  fi
  code=$(git -C "$root" rev-list --count HEAD)
fi
if [[ ! $code =~ ^[1-9][0-9]{0,9}$ ]] || (( code > 2100000000 )); then
  echo "Android version code must be an integer from 1 to 2100000000." >&2
  exit 1
fi
debug=()
if (( release )); then
  apk=Halo3ODST-Android-arm64.apk
  for var in ODST_ANDROID_KEYSTORE ODST_ANDROID_KEYSTORE_PASS ODST_ANDROID_KEY_ALIAS ODST_ANDROID_KEY_PASS; do
    if [[ -z ${!var:-} ]]; then echo "Release signing requires $var." >&2; exit 1; fi
  done
  if [[ $ODST_ANDROID_KEYSTORE -ef $out/debug.keystore || $ODST_ANDROID_KEY_ALIAS == androiddebugkey ]]; then
    echo "Release signing requires a dedicated release key." >&2
    exit 1
  fi
  signing=(--ks "$ODST_ANDROID_KEYSTORE" --ks-key-alias "$ODST_ANDROID_KEY_ALIAS"
           --ks-pass env:ODST_ANDROID_KEYSTORE_PASS --key-pass env:ODST_ANDROID_KEY_PASS)
else
  apk=odst-debug.apk
  key=$out/debug.keystore
  debug+=(--debug-mode)
  if [[ ! -f $key ]]; then
    "$jdk/bin/keytool" -genkeypair -keystore "$key" -storepass android -keypass android \
      -alias androiddebugkey -dname "CN=Android Debug" -keyalg RSA -keysize 2048 -validity 10000
  fi
  signing=(--ks "$key" --ks-pass pass:android --ks-key-alias androiddebugkey)
fi

cp "$here/assets/pipeline_keys.bin" "$here"/assets/pipeline_keys.v2.*.bin "$here"/assets/menu_pipeline_keys.*.bin "$stage/assets/"
for seed in "$stage"/assets/pipeline_keys*.bin; do
  [[ -s $seed ]] || { echo "Empty pipeline seed: $seed" >&2; exit 1; }
done
pack=${ODST_ANDROID_PERFORMANCE_PACK-"$root/tmp/work/performance-shaders/odst_shaders_performance.pack"}
if [[ ! -s $pack && -s "$root/local/odst/shaders/odst_shaders_performance.pack" ]]; then
  pack="$root/local/odst/shaders/odst_shaders_performance.pack"
fi
if [[ -n $pack && -s $pack ]]; then
  cp "$pack" "$stage/assets/odst_shaders_performance.pack"
  pack=$stage/assets/odst_shaders_performance.pack
  read -r magic format header_size file_size < <(od -An --endian=little -tu4 -N16 "$pack")
  crc=$(od -An --endian=little -tx4 -j60 -N4 "$pack" | tr -d ' ')
  if [[ $magic != $((0x50533348)) || $format != 2 || $header_size != 96 ||
        $file_size != "$(wc -c < "$pack")" || ! -s "$stage/assets/pipeline_keys.v2.$crc.bin" ]]; then
    echo "Bundled v2 Performance pack (crc=$crc) does not match a valid pipeline_keys.v2.$crc.bin seed." >&2
    exit 1
  fi
  (cd "$stage/assets" && sha256sum odst_shaders_performance.pack > performance.sha256)
elif (( release )) || [[ -n ${ODST_ANDROID_PERFORMANCE_PACK:-} ]]; then
  echo "Required Performance shader pack is missing or empty: $pack" >&2
  exit 1
else
  echo "Building without a bundled shader pack. Setup can import or download one."
fi
printf '%s\n' "${ODST_UPDATE_URL:-https://api.github.com/repos/summers-aaron/halo-3-odst/releases?per_page=20}" > "$stage/assets/update-url.txt"

"$tools/aapt2" compile --dir "$here/res" -o "$stage/resources.zip"
"$tools/aapt2" link --manifest "$here/AndroidManifest.xml" --java "$stage/generated" \
  "${debug[@]}" --version-name "$version" --version-code "$code" --min-sdk-version "$minimum_api" \
  --target-sdk-version "$target_api" -I "$platform" -A "$stage/assets" -0 pack -0 webp \
  -o "$stage/unsigned.apk" "$stage/resources.zip"
sources=("$here"/src/io/github/summers_aaron/halo3odst/*.java "$stage"/generated/io/github/summers_aaron/halo3odst/R.java)
"$jdk/bin/javac" -J-Djava.io.tmpdir="$TMPDIR" --release 8 -encoding UTF-8 -Xlint:all -Werror \
  -classpath "$platform" -d "$stage/classes" "${sources[@]}"
"$jdk/bin/jar" -J-Djava.io.tmpdir="$TMPDIR" cf "$stage/classes.jar" -C "$stage/classes" .
"$tools/d8" -JDjava.io.tmpdir="$TMPDIR" --release --lib "$platform" --min-api "$minimum_api" \
  --output "$stage/dex" "$stage/classes.jar"
"$strip" --strip-unneeded -o "$stage/lib/arm64-v8a/libodst.so" "$build/libodst.so"
"$strip" --strip-unneeded -o "$stage/lib/arm64-v8a/libodst_settings.so" "$build/libodst_settings.so"
(cd "$stage/dex" && zip -q ../unsigned.apk classes.dex)
(cd "$stage" && zip -q -0 unsigned.apk lib/arm64-v8a/libodst{,_settings}.so)
"$tools/zipalign" -f -P 16 4 "$stage/unsigned.apk" "$stage/aligned.apk"
"$tools/apksigner" sign "${signing[@]}" --v4-signing-enabled false --out "$stage/signed.apk" "$stage/aligned.apk"
"$tools/apksigner" verify "$stage/signed.apk"
"$tools/zipalign" -c -P 16 4 "$stage/signed.apk"
debuggable=true
if (( release )); then debuggable=false; fi
"$tools/aapt2" dump xmltree --file AndroidManifest.xml "$stage/signed.apk" > "$stage/manifest.txt"
grep -Eq "android:debuggable\([^)]*\)=$debuggable$" "$stage/manifest.txt"
for asset in "$stage"/assets/*; do
  [[ -f $asset ]] || continue
  unzip -p "$stage/signed.apk" "assets/$(basename "$asset")" | cmp - "$asset"
done
mv "$stage/signed.apk" "$stage/$apk"
if (( release )); then
  (cd "$stage" && sha256sum "$apk" > "$apk.sha256")
fi
rm -f "$build/$apk.idsig"
mv -f "$stage/$apk" "$build/$apk"
if (( release )); then mv -f "$stage/$apk.sha256" "$build/$apk.sha256"; fi
echo "$build/$apk"
