#!/usr/bin/env bash
# Prepare filtered object lists for the native probe linkers.
set -euo pipefail
target=$1 build=$(cd "$2" && pwd) arch=${3:-x86_64}
port=$(cd "$(dirname "$0")/.." && pwd)
out=$build/stage1
mkdir -p "$out"
# The SDK units the port replaces (sdk-replaced-units.txt) compile with the game but are not linked.
{
  if [ "$target" = android ]; then
    cat "$build/android-objects.txt"
  else
    find "$build/CMakeFiles/halo3_game.dir" "$build/CMakeFiles/halo3_runtime.dir" "$build/CMakeFiles/halo3_data.dir" \
      "$build/CMakeFiles/halo3_gpu.dir" "$build/CMakeFiles/halo3_sdk.dir" -name '*.obj' -o -name '*.o'
  fi
} \
  | grep -v '/CMakeFiles/[^/]*\.dir/CMakeC' \
  | awk -v game="$build/CMakeFiles/halo3_game.dir/" '
      FNR == NR { if ($0 !~ /^#/ && NF) units["/" $1] = 1; next }
      index($0, game) == 1 {
        unit = $0; sub(/\.(o|obj)$/, "", unit)
        for (u in units) if (substr(unit, length(unit) - length(u) + 1) == u) next
      }
      { print }' "$port/build/sdk-replaced-units.txt" - \
  | sort > "$out/objects.txt"
echo "link-stage1: $(wc -l < "$out/objects.txt") objects ($target/$arch;" \
  "$(grep -c '^src/' "$port/build/sdk-replaced-units.txt") SDK units replaced by the port left out)"

opt_level=2
if grep -q '^CMAKE_BUILD_TYPE:STRING=Release$' "$build/CMakeCache.txt" 2>/dev/null; then
  opt_level=3
fi
jobs=${JOBS:-8}
has_bitcode=0
if [ -s "$out/objects.txt" ] && grep -q 'LLVM.*bitcode' < <(file -f "$out/objects.txt" 2>/dev/null); then
  has_bitcode=1
fi

case $target in
windows) ;;
linux|android)
  # MS-mangled names carry `@`, which ELF linkers read as symbol versions: link renamed copies (elf-names.sh).
  # On x86_64 Linux and ARM64 Android, game/SDK objects use ms_abi so their libc/libm calls are redirected to __ms_* wrappers.
  # Under ThinLTO, MS-ABI bitcode runs through llvm-lto2 first (lto-ms-elf.sh), while host SysV bitcode links
  # via lld ThinLTO at the final link.
  ms_map=
  if [ "$arch" = x86_64 ] || [ "$arch" = aarch64 ]; then
    ms_map=$port/sdk/runtime/ms_libc_linux64.map
  fi
  if [ "$has_bitcode" = 1 ]; then
    grep -E '/CMakeFiles/(halo3_game|halo3_sdk)\.dir/' "$out/objects.txt" > "$out/ms-objects.txt" || true
    grep -vE '/CMakeFiles/(halo3_game|halo3_sdk)\.dir/' "$out/objects.txt" > "$out/host-objects.txt" || true
    "$port/build/lto-ms-elf.sh" \
      --ms-list "$out/ms-objects.txt" \
      --host-list "$out/host-objects.txt" \
      --out-dir "$out/lto-ms" \
      --out-list "$out/ms-elf.txt" \
      --cache-dir "$out/lto-cache-ms" \
      --opt "$opt_level" \
      --jobs "$jobs" \
      --deny-list "$port/sdk/runtime/host-deny-linux.txt" \
      --keep-exports 1 \
      --emulated-tls "$([ "$target" = android ] && echo 1 || echo 0)" \
      ${ms_map:+--ms-map "$ms_map"}
    cat "$out/ms-elf.txt" "$out/host-objects.txt" > "$out/objects-elf.txt"
  else
    mkdir -p "$out/elf"
    if [ -n "$ms_map" ]; then
      sed "s|^$build/CMakeFiles/||" "$out/objects.txt" | grep -E '^(halo3_game|halo3_sdk)\.dir/' \
        | xargs -P"$jobs" -I{} "$port/build/elf-names.sh" "$build/CMakeFiles/{}" "$out/elf/{}" "$ms_map"
      sed "s|^$build/CMakeFiles/||" "$out/objects.txt" | grep -vE '^(halo3_game|halo3_sdk)\.dir/' \
        | xargs -P"$jobs" -I{} "$port/build/elf-names.sh" "$build/CMakeFiles/{}" "$out/elf/{}"
    else
      sed "s|^$build/CMakeFiles/||" "$out/objects.txt" \
        | xargs -P"$jobs" -I{} "$port/build/elf-names.sh" "$build/CMakeFiles/{}" "$out/elf/{}"
    fi
    sed "s|^$build/CMakeFiles/|$out/elf/|" "$out/objects.txt" > "$out/objects-elf.txt"
  fi
  if [ "$target" = android ]; then
    printf '{ global: ANativeActivity_onCreate; Java_io_github_summers_1aaron_halo3odst_PipelinePrewarm_compile; Java_io_github_summers_1aaron_halo3odst_PipelinePrewarm_compileChunk; local: *; };\n' > "$out/hide.ver"
    stub_compiler="$4"
    stub_target="$5"
    stub_sysroot="$6"
    "$stub_compiler" --target="$stub_target" --sysroot="$stub_sysroot" -shared -static-libstdc++ -o "$build/libodst.so" \
      @"$out/objects-elf.txt" -landroid -llog -laaudio -lz -lm -ldl \
      -Wl,--no-undefined,--allow-multiple-definition,--no-dependent-libraries,-soname,libodst.so \
      -Wl,-z,max-page-size=16384,--build-id=sha1,--version-script="$out/hide.ver" \
      -Wl,-Map="$out/odst.map" > "$out/link.log" 2>&1 || { tail -40 "$out/link.log"; exit 1; }
    echo "link-stage1: $build/libodst.so (0 fillers, 0 stubs)"
  fi
  ;;
*)
  echo "link-stage1: unknown target $target" >&2; exit 2 ;;
esac
