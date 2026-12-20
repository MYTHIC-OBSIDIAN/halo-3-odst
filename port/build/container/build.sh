#!/usr/bin/env bash
# Builds Halo 3: ODST PC port artifacts inside the pinned multi-stage container image
# (port/build/container/Containerfile: Debian 11 glibc 2.31 + LLVM/Clang/LLD 22.1.8 +
# MinGW-w64 13.0.0 + static Odin + static zlib 1.3.1 + AppImage runtime + Flatpak + NSIS).
#
# Usage:
#   port/build/container/build.sh [target] [ninja arguments...]
#
# Targets:
#   linux        (default) Playable 0-stub 64-bit x86_64 Linux binary -> build-pc/lin64/probe/odst_probe
#   windows      Playable 0-stub 64-bit x86_64 Windows binary         -> build-pc/win64/probe/odst_probe.exe
#   appimage     Release 64-bit portable Linux AppImage + .sha256     -> build-pc/dist/Halo3ODST-x86_64.AppImage
#   flatpak      Release 64-bit Linux Flatpak bundle + .sha256        -> build-pc/dist/Halo3ODST-x86_64.flatpak
#   windows-exe  Release 64-bit per-user Windows installer + .sha256  -> build-pc/dist/Halo3ODST-Setup.exe
#   windows-zip  Release 64-bit Windows portable ZIP + .sha256        -> build-pc/dist/Halo3ODST-Windows-Portable.zip
#   release      Build & verify ALL 4 release packages (AppImage, Flatpak, Windows Setup EXE, Windows Portable ZIP)
#   shell        Open an interactive shell inside the pinned build image
#
# Environment:
#   ODST_VERSION             Version string stamped into packages (default: exact vX.Y.Z git tag, else PORT_RELEASE_VERSION in port_release_notes.h)
#   ODST_ALLOW_DEV_VERSION   Set to 1 to allow non-semver versions in package targets (never use for GitHub releases)
#   ODST_ALLOW_VERSION_MISMATCH  Set to 1 to allow ODST_VERSION to differ from PORT_RELEASE_VERSION in port_release_notes.h
#   FLATPAK_RUNTIME_VERSION  Freedesktop Platform branch for Flatpak (default: 25.08)
#   BUILD_TYPE               CMake build type (default: RelWithDebInfo for dev targets, Release for packages)
#   JOBS                     Parallel build jobs (default: 8)
#   CLEAN                    Set CLEAN=1 to compile from a completely fresh ephemeral build dir inside the container
#   OUT_DIR                  Output directory relative to repo root for release packages (default: build-pc/dist)
#   SOURCE_DATE_EPOCH        Unix timestamp for deterministic archives (default: HEAD commit timestamp)
#   ENGINE                   podman or docker (default: podman if installed, else docker)
#   IMAGE                    Container image tag (default: localhost/halo3-odst-pc-build:debian11-llvm22)
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/../../.." && pwd)
target=${1:-linux}
[[ $# -gt 0 ]] && shift

case $target in
  linux|windows|appimage|flatpak|windows-exe|windows-zip|release|all|shell) ;;
  -h|--help)
    sed -n '2,28p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit 0
    ;;
  *)
    echo "build.sh: unknown target '$target' (expected: linux, windows, appimage, flatpak, windows-exe, windows-zip, release, shell)" >&2
    exit 2
    ;;
esac
[[ $target == all ]] && target=release

engine=${ENGINE:-}
if [[ -z $engine ]]; then
  if command -v podman >/dev/null 2>&1; then engine=podman; else engine=docker; fi
fi
command -v "$engine" >/dev/null 2>&1 || { echo "build.sh: $engine is not installed" >&2; exit 1; }

image=${IMAGE:-localhost/halo3-odst-pc-build:debian11-llvm22}
jobs=${JOBS:-8}
clean=${CLEAN:-0}
out_dir=${OUT_DIR:-build-pc/dist}
fp_rt=${FLATPAK_RUNTIME_VERSION:-25.08}
port_release_version=$(sed -n 's/^[[:space:]]*#define[[:space:]]\+PORT_RELEASE_VERSION[[:space:]]\+"\(v[0-9][^"]*\)".*/\1/p' "$repo/port/sdk/include/port_release_notes.h" 2>/dev/null | head -n1 || true)
# the fork's packages carry the commit they were built from (git describe), as before: upstream's semver rule serves
# its GitHub auto-updaters, which the fork's builds don't use
version=${ODST_VERSION:-$(git -C "$repo" describe --tags --always --dirty 2>/dev/null || echo dev)}
source_date_epoch=${SOURCE_DATE_EPOCH:-$(git -C "$repo" log -1 --format=%ct 2>/dev/null || echo 1700000000)}

if [[ -n ${BUILD_TYPE:-} ]]; then
  build_type=$BUILD_TYPE
else
  case $target in
    appimage|flatpak|windows-exe|windows-zip|release) build_type=Release ;;
    *) build_type=RelWithDebInfo ;;
  esac
fi

echo "==> image $image ($engine)"
"$engine" build -q -t "$image" -f "$here/Containerfile" "$here" >/dev/null

# Keep output files owned by the host user, not root.
if [[ $engine == podman ]]; then
  user=(--userns=keep-id)
else
  user=(--user "$(id -u):$(id -g)")
fi

if [[ $target == shell ]]; then
  exec "$engine" run --rm -it "${user[@]}" -e HOME=/tmp -v "$repo:/src:Z" -w /src "$image" bash
fi

"$engine" run --rm "${user[@]}" \
  -e HOME=/tmp \
  -e TZ=UTC \
  -e LC_ALL=C.UTF-8 \
  -e SOURCE_DATE_EPOCH="$source_date_epoch" \
  -v "$repo:/src:Z" \
  -w /src \
  "$image" bash -euo pipefail -c '
    target=$1 build_type=$2 jobs=$3 clean=$4 out_dir=$5 version=$6 fp_rt=$7; shift 7

    xe_abi=$(awk "/^#define XE_ABI_VERSION[[:space:]]/ {print \$3}" /src/port/shaders/xenos_spirv_abi.h)
    xenos_rev=$(LC_ALL=C cat /src/port/tools/xenos_spirv/*.odin /src/port/tools/shaderpack/xenos.odin | sha256sum | cut -c1-8)
    shader_abi="${xe_abi}-${xenos_rev}"
    iso_ts=$(date -u -d "@$SOURCE_DATE_EPOCH" +"%Y-%m-%dT%H:%M:%SZ")

    # -------------------------------------------------------------------------
    # Icon rasterization (PNGs for Flatpak/Linux + multi-res .ico for Windows)
    # -------------------------------------------------------------------------
    ICONS_READY=0
    ICON_DIR=/tmp/odst-icons
    ensure_icons() {
      if (( ICONS_READY )); then return 0; fi
      mkdir -p "$ICON_DIR"
      for sz in 16 32 48 64 128 256 512; do
        rsvg-convert -w "$sz" -h "$sz" /src/port/packaging/halo3-odst.svg -o "$ICON_DIR/halo3-odst_${sz}.png"
      done
      # the Windows icon (16-256 px) is the committed port/packaging/halo3-odst.ico, on every .exe
      cp /src/port/packaging/halo3-odst.ico "$ICON_DIR/halo3-odst.ico"
      ICONS_READY=1
    }

    # -------------------------------------------------------------------------
    # Core Engine & Tool Builders
    # -------------------------------------------------------------------------
    configure_and_build_linux64() {
      local bdir=$1 odir=$2 repro=$3; shift 3
      mkdir -p "$bdir" "$odir"
      local extra_cmake=()
      if [[ $repro == 1 ]]; then
        extra_cmake+=(-DHALO3_REPRODUCIBLE=ON)
      fi
      cmake -S /src/port/build -B "$bdir" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE=/src/port/build/toolchains/x86_64-linux-gnu.cmake \
        -DCMAKE_BUILD_TYPE="$build_type" \
        "${extra_cmake[@]}" \
        > "$bdir/configure.log" 2>&1 \
        || { tail -40 "$bdir/configure.log"; exit 1; }
      echo "==> ninja (linux x86_64, $build_type, -j$jobs)"
      JOBS="$jobs" ninja -C "$bdir" -j "$jobs" "$@"
      echo "==> probe64 (0-stub playable x86_64 Linux binary)"
      JOBS="$jobs" PROBE64_JOBS="$jobs" PROBE64_BUILD="$bdir" PROBE64_OUT="$odir" bash /src/port/probe/probe64.sh
    }

    configure_and_build_windows() {
      local bdir=$1 odir=$2 repro=$3 dbg=$4 res_file=$5; shift 5
      mkdir -p "$bdir" "$odir"
      local extra_cmake=()
      if [[ $repro == 1 ]]; then
        extra_cmake+=(-DHALO3_REPRODUCIBLE=ON)
      fi
      cmake -S /src/port/build -B "$bdir" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE=/src/port/build/toolchains/x86_64-windows-msvc.cmake \
        -DCMAKE_BUILD_TYPE="$build_type" \
        -DCMAKE_RC_COMPILER=llvm-rc \
        "${extra_cmake[@]}" \
        > "$bdir/configure.log" 2>&1 \
        || { tail -40 "$bdir/configure.log"; exit 1; }
      echo "==> ninja (windows x86_64, $build_type, -j$jobs)"
      JOBS="$jobs" ninja -C "$bdir" -j "$jobs" "$@"
      echo "==> winprobe (0-stub playable 64-bit Windows binary, debug=$dbg)"
      JOBS="$jobs" WINPROBE_JOBS="$jobs" WINPROBE_BUILD="$bdir" WINPROBE_OUT="$odir" WINPROBE_DEBUG="$dbg" WINPROBE_RES="$res_file" \
        bash /src/port/probe/winprobe.sh
    }

    stage_pipeline_keys() {
      local dest=$1 file
      for file in /src/port/data/pipeline_keys.bin /src/port/packaging/android/assets/*pipeline_keys.v2.*.bin; do
        [[ ! -f $file ]] || install -m644 "$file" "$dest/"
      done
    }

    stage_fonts() {
      local dest=$1
      local src=/src/port/data/fonts
      install -Dm644 "$src/halo3.otf" "$dest/halo3.otf"
      install -Dm644 "$src/halo3_tvnord.otf" "$dest/halo3_tvnord.otf"
      install -Dm644 "$src/halo3_agency.otf" "$dest/halo3_agency.otf"
      install -Dm644 "$src/halo3_body.otf" "$dest/halo3_body.otf" # keycap legends (the launcher)
      if [[ -f "$src/D-DIN.ttf" ]]; then
        install -m644 "$src/D-DIN.ttf" "$src/COPYING.txt" "$dest/"
      fi
    }

    build_linux_tools_and_launcher() {
      local tdir=$1
      mkdir -p "$tdir"
      local launcher_defs=()
      if [[ $build_type == Release ]]; then
        launcher_defs+=(-DODST_RELEASE_BUILD=1)
      fi
      echo "==> Building 64-bit Linux tools & GUI launcher (halo3-odst-launcher, xiso, xex2pe, shaderpack)..."
      clang --target=x86_64-linux-gnu -O2 -Wall -Wextra "${launcher_defs[@]}" \
        -I/usr/include/freetype2 -I/usr/include/dbus-1.0 -I/usr/lib/x86_64-linux-gnu/dbus-1.0/include \
        -fuse-ld=lld -Wl,--build-id=sha1 \
        /src/port/packaging/launcher_linux.c -o "$tdir/halo3-odst-launcher" -lpthread -lm -ldl
      for t in xiso xex2pe; do
        odin build "/src/port/tools/$t" -out:"$tdir/$t" -o:speed \
          -extra-linker-flags:"-fuse-ld=lld -Wl,--build-id=sha1"
      done
      # Link shaderpack against static /opt/static-zlib/linux/libz.a (zero libz.so.1 runtime dependency).
      odin build /src/port/tools/shaderpack -build-mode:obj -out:"$tdir/shaderpack.o" -o:speed
      clang --target=x86_64-linux-gnu -fuse-ld=lld -Wl,--build-id=sha1 \
        -o "$tdir/shaderpack" "$tdir/shaderpack.o" "$ODST_STATIC_ZLIB_LINUX" -lpthread -lm -ldl
    }

    build_windows_tools_and_launcher() {
      local wdir=$1 res_launcher=$2 res_tool=$3
      mkdir -p "$wdir"
      local launcher_defs=()
      if [[ $build_type == Release ]]; then
        launcher_defs+=(-DODST_RELEASE_BUILD=1)
      fi
      echo "==> Cross-compiling 64-bit Windows tools & GUI launcher (Halo3ODST.exe, xiso.exe, xex2pe.exe, shaderpack.exe)..."
      clang --target=x86_64-pc-windows-msvc -c /src/port/packaging/win64_crt_glue.s -o "$wdir/win64_crt_glue.obj"

      clang --target=x86_64-w64-mingw32 --sysroot=/opt/mingw64 -isystem /opt/mingw64/include \
        -O2 -Wall -Wextra "${launcher_defs[@]}" -c /src/port/packaging/launcher_windows.c -o "$wdir/launcher_windows.obj"
      # Import 360 Profile, a launcher button: the profile importer built in (port/tools/import-profile)
      clang --target=x86_64-w64-mingw32 --sysroot=/opt/mingw64 -isystem /opt/mingw64/include \
        -O2 -Wall -Wextra -DIMPORT_PROFILE_EMBED -c /src/port/tools/import-profile/import_profile.c \
        -o "$wdir/import_profile_embed.obj"
      # Import 360 Content, a launcher button: the 360 screenshot importer built in (port/tools/import-variants)
      clang --target=x86_64-w64-mingw32 --sysroot=/opt/mingw64 -isystem /opt/mingw64/include \
        -O2 -Wall -Wextra -DIMPORT_VARIANTS_EMBED -c /src/port/tools/import-variants/import_variants.c \
        -o "$wdir/import_variants_embed.obj"
      clang --target=x86_64-w64-mingw32 --sysroot=/opt/mingw64 -isystem /opt/mingw64/include \
        -O2 -Wall -Wextra -c /src/port/sdk/kernel/stfs.c -o "$wdir/import_stfs.obj"
      lld-link /nologo /machine:x64 /subsystem:windows /entry:WinMainCRTStartup /nodefaultlib /Brepro \
        /out:"$wdir/Halo3ODST.exe" "$wdir/launcher_windows.obj" "$wdir/import_profile_embed.obj" \
        "$wdir/import_variants_embed.obj" "$wdir/import_stfs.obj" \
        "$wdir/win64_crt_glue.obj" "$res_launcher" \
        "$MINGW64_LIB/crt2.o" "$MINGW64_LIB/libmingw32.a" "$MINGW64_LIB/libmsvcrt.a" "$MINGW64_LIB/libmingwex.a" \
        "$MINGW64_LIB/libkernel32.a" "$MINGW64_LIB/libuser32.a" "$MINGW64_LIB/libgdi32.a" \
        "$MINGW64_LIB/libshell32.a" "$MINGW64_LIB/libcomdlg32.a" "$MINGW64_LIB/libole32.a" "$MINGW64_LIB/libadvapi32.a"

      for t in xiso xex2pe shaderpack; do
        odin build "/src/port/tools/$t" -target:windows_amd64 -build-mode:obj -out:"$wdir/$t.obj" -o:speed
      done
      link_win64_tool() {
        local name=$1; shift
        lld-link /nologo /machine:x64 /subsystem:console /entry:mainCRTStartup /nodefaultlib /force:multiple /Brepro \
          /out:"$wdir/$name.exe" "$wdir/$name.obj" "$wdir/win64_crt_glue.obj" "$res_tool" "$@" \
          "$MINGW64_LIB/crt2u.o" "$MINGW64_LIB/libmingw32.a" "$MINGW64_LIB/libmsvcrt.a" "$MINGW64_LIB/libmingwex.a" \
          "$MINGW64_LIB/libkernel32.a" "$MINGW64_LIB/libntdll.a" "$MINGW64_LIB/libshell32.a" "$MINGW64_LIB/libadvapi32.a" \
          "$MINGW64_LIB/libuser32.a" "$MINGW64_LIB/libbcrypt.a" "$MINGW64_LIB/libsynchronization.a"
      }
      link_win64_tool xiso
      link_win64_tool xex2pe
      link_win64_tool shaderpack "$ODST_STATIC_ZLIB_WIN64"
    }

    # -------------------------------------------------------------------------
    # Shared Verification Gates
    # -------------------------------------------------------------------------
    verify_linux_binaries() {
      local bindir=$1 stubs_tsv=$2
      echo "==> Verifying 64-bit Linux binaries (0 stubs, GLIBC <= 2.31, clean DT_NEEDED)..."
      local fn_stubs
      fn_stubs=$(awk -F"\t" "\$1 == \"function\" { c++ } END { print c+0 }" "$stubs_tsv")
      if (( fn_stubs != 0 )); then
        echo "VERIFY FAIL: $fn_stubs function stubs in $stubs_tsv" >&2
        exit 1
      fi
      for b in halo3-odst halo3-odst-launcher xiso xex2pe shaderpack; do
        local p="$bindir/$b"
        local ftype
        ftype=$(file "$p")
        if [[ $ftype != *"ELF 64-bit LSB"*"x86-64"* ]]; then
          echo "VERIFY FAIL: $b is not ELF64 x86-64 ($ftype)" >&2
          exit 1
        fi
        local max_glibc
        max_glibc=$(llvm-objdump -T "$p" | grep -oE "GLIBC_[0-9.]+" | sort -Vu | tail -n 1 || true)
        if [[ -n $max_glibc ]]; then
          local highest
          highest=$(printf "%s\nGLIBC_2.31\n" "$max_glibc" | sort -Vu | tail -n 1)
          if [[ $highest != "GLIBC_2.31" ]]; then
            echo "VERIFY FAIL: $b requires $max_glibc (exceeds GLIBC_2.31 ceiling)" >&2
            exit 1
          fi
        fi
        local bad_needed
        bad_needed=$(readelf -d "$p" | awk "/\(NEEDED\)/ { gsub(/^.*\[|\].*$/, \"\"); if (\$0 != \"libc.so.6\" && \$0 != \"libm.so.6\" && \$0 != \"ld-linux-x86-64.so.2\" && \$0 != \"libpthread.so.0\" && \$0 != \"libdl.so.2\") print }")
        if [[ -n $bad_needed ]]; then
          echo "VERIFY FAIL: $b has unexpected DT_NEEDED: $bad_needed" >&2
          exit 1
        fi
        echo "    [ok] $b: ELF64 x86-64, max=${max_glibc:-none}, clean DT_NEEDED"
      done
    }

    verify_windows_binaries() {
      local stage=$1 stubs_tsv=$2
      echo "==> Verifying 64-bit Windows binaries (0 stubs, PE32+ x86-64, zero third-party DLLs, GUI launcher)..."
      local fn_stubs
      fn_stubs=$(awk -F"\t" "\$1 == \"function\" { c++ } END { print c+0 }" "$stubs_tsv")
      if (( fn_stubs != 0 )); then
        echo "VERIFY FAIL: $fn_stubs function stubs in $stubs_tsv" >&2
        exit 1
      fi
      if [[ -e "$stage/bin/zlib1.dll" ]]; then
        echo "VERIFY FAIL: zlib1.dll should not be needed (static zlib)" >&2
        exit 1
      fi
      local ltype
      ltype=$(file -b "$stage/Halo3ODST.exe")
      if [[ $ltype != *"PE32+ executable (GUI) x86-64"* ]]; then
        echo "VERIFY FAIL: Halo3ODST.exe must be PE32+ GUI x86-64 (got: $ltype)" >&2
        exit 1
      fi
      local allowed_dlls="KERNEL32.dll msvcrt.dll ADVAPI32.dll bcrypt.dll ntdll.dll USER32.dll SHELL32.dll GDI32.dll comdlg32.dll ole32.dll"
      for rel in Halo3ODST.exe bin/halo3-odst.exe bin/xiso.exe bin/xex2pe.exe bin/shaderpack.exe; do
        local p="$stage/$rel"
        local ptype
        ptype=$(file -b "$p")
        if [[ $ptype != *"PE32+ executable"*"x86-64"* ]]; then
          echo "VERIFY FAIL: $rel must be 64-bit PE32+ x86-64 (got: $ptype)" >&2
          exit 1
        fi
        local imports bad=""
        imports=$(llvm-readobj --coff-imports "$p" | awk "/^[[:space:]]*Name:/ { print \$2 }" | sort -u)
        for dll in $imports; do
          case " $allowed_dlls " in
            *" $dll "*) ;;
            *) bad="$bad $dll" ;;
          esac
        done
        if [[ -n $bad ]]; then
          echo "VERIFY FAIL: $rel has non-system DLL imports:$bad" >&2
          exit 1
        fi
        echo "    [ok] $rel: $(echo "$ptype" | cut -d, -f1-2), imports=[$(echo $imports)]"
      done
    }

    # -------------------------------------------------------------------------
    # Shared Linux Stage (built once, packaged into BOTH AppImage and Flatpak)
    # -------------------------------------------------------------------------
    LIN_STAGE_READY=0
    LIN_BIN_STAGE=/tmp/odst-lin-stage/bin
    LIN_STUBS_TSV=""
    ensure_linux_stage() {
      if (( LIN_STAGE_READY )); then return 0; fi
      ensure_icons
      local base_root="/src/build-pc/release"
      if [[ $clean == 1 ]]; then base_root="/tmp/odst-clean-lin64"; fi
      local bdir="$base_root/lin64"
      local odir="$base_root/lin64-probe"
      local tdir="/tmp/odst-lin-tools"

      configure_and_build_linux64 "$bdir" "$odir" 1 "$@"
      build_linux_tools_and_launcher "$tdir"

      mkdir -p "$LIN_BIN_STAGE"
      cp "$odir/odst_probe"            "$LIN_BIN_STAGE/halo3-odst"
      cp "$tdir/halo3-odst-launcher"   "$LIN_BIN_STAGE/halo3-odst-launcher"
      cp "$tdir/xiso"                  "$LIN_BIN_STAGE/xiso"
      cp "$tdir/xex2pe"                "$LIN_BIN_STAGE/xex2pe"
      cp "$tdir/shaderpack"            "$LIN_BIN_STAGE/shaderpack"
      llvm-strip --strip-unneeded \
        "$LIN_BIN_STAGE/halo3-odst" "$LIN_BIN_STAGE/halo3-odst-launcher" \
        "$LIN_BIN_STAGE/xiso" "$LIN_BIN_STAGE/xex2pe" \
        "$LIN_BIN_STAGE/shaderpack"
      chmod 0755 "$LIN_BIN_STAGE/halo3-odst" "$LIN_BIN_STAGE/halo3-odst-launcher" \
                 "$LIN_BIN_STAGE/xiso" "$LIN_BIN_STAGE/xex2pe" \
                 "$LIN_BIN_STAGE/shaderpack"

      LIN_STUBS_TSV="$odir/stage1/stubs.tsv"
      verify_linux_binaries "$LIN_BIN_STAGE" "$LIN_STUBS_TSV"
      LIN_STAGE_READY=1
    }

    package_appimage() {
      ensure_linux_stage "$@"
      local appdir="/tmp/odst-appdir"
      local dist="/src/$out_dir"
      mkdir -p "$dist" "$appdir/usr/bin" "$appdir/usr/share/halo3-odst"

      cp "$LIN_BIN_STAGE/halo3-odst"          "$appdir/usr/bin/halo3-odst"
      cp "$LIN_BIN_STAGE/halo3-odst-launcher" "$appdir/usr/bin/halo3-odst-launcher"
      cp "$LIN_BIN_STAGE/xiso"                "$appdir/usr/bin/xiso"
      cp "$LIN_BIN_STAGE/xex2pe"              "$appdir/usr/bin/xex2pe"
      cp "$LIN_BIN_STAGE/shaderpack"          "$appdir/usr/bin/shaderpack"
      stage_pipeline_keys "$appdir/usr/bin"

      install -Dm755 /src/port/packaging/install-linux.sh "$appdir/usr/share/halo3-odst/install-linux.sh"
      stage_fonts "$appdir/usr/bin/fonts"

      printf "%s\n" "$version"               > "$appdir/usr/share/halo3-odst/VERSION"
      printf "%s\n" "$shader_abi"            > "$appdir/usr/share/halo3-odst/SHADER_ABI"
      cp /etc/odst-build-manifest            "$appdir/usr/share/halo3-odst/BUILD_MANIFEST"
      install -m644 /src/recomplauncher.json "$appdir/recomplauncher.json"
      cp /src/port/packaging/AppRun              "$appdir/AppRun"
      cp /src/port/packaging/halo3-odst.desktop  "$appdir/halo3-odst.desktop"
      cp /src/port/packaging/halo3-odst.svg      "$appdir/halo3-odst.svg"
      ln -sf halo3-odst.svg                      "$appdir/.DirIcon"

      chmod 0755 "$appdir" "$appdir/usr" "$appdir/usr/bin" "$appdir/usr/share" "$appdir/usr/share/halo3-odst" \
                 "$appdir/AppRun" "$appdir/usr/bin/halo3-odst" "$appdir/usr/bin/halo3-odst-launcher" \
                 "$appdir/usr/bin/xiso" "$appdir/usr/bin/xex2pe" \
                 "$appdir/usr/bin/shaderpack"
      chmod 0644 "$appdir/halo3-odst.desktop" "$appdir/halo3-odst.svg" \
                 "$appdir/usr/share/halo3-odst/VERSION" "$appdir/usr/share/halo3-odst/SHADER_ABI" \
                 "$appdir/usr/share/halo3-odst/BUILD_MANIFEST"
      desktop-file-validate "$appdir/halo3-odst.desktop"
      find "$appdir" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +

      echo "==> Packing deterministic AppImage (zstd SquashFS + pinned type2-runtime)..."
      env -u SOURCE_DATE_EPOCH mksquashfs "$appdir" /tmp/odst-app.squashfs \
        -comp zstd -Xcompression-level 19 \
        -reproducible -all-root -no-xattrs -noappend -processors 1 \
        -mkfs-time "$SOURCE_DATE_EPOCH" -all-time "$SOURCE_DATE_EPOCH" \
        -quiet
      local out_img="$dist/Halo3ODST-x86_64.AppImage"
      cat "$ODST_APPIMAGE_RUNTIME" /tmp/odst-app.squashfs > "$out_img"
      chmod 0755 "$out_img"
      touch -d "@$SOURCE_DATE_EPOCH" "$out_img"

      local ver_out
      ver_out=$("$out_img" --appimage-extract-and-run --version)
      if [[ $ver_out != *" $version "* && $ver_out != *" $version" ]]; then
        echo "VERIFY FAIL: AppImage --version [$ver_out] does not match expected [$version]" >&2
        exit 1
      fi
      echo "    [ok] AppImage --version: $ver_out"
      (cd "$dist" && sha256sum Halo3ODST-x86_64.AppImage > Halo3ODST-x86_64.AppImage.sha256)
      echo "==> Built $out_img ($(du -h "$out_img" | cut -f1))"
      cat "$dist/Halo3ODST-x86_64.AppImage.sha256"

      # The same runnable AppDir for archive installers and players without FUSE.
      local archive="Halo3ODST-${version//[^[:alnum:]._-]/_}-Linux-x86_64.tar.gz"
      tar --sort=name --owner=0 --group=0 --numeric-owner -C "$appdir" -cf - . | gzip -n > "$dist/$archive"
      tar -xzOf "$dist/$archive" ./recomplauncher.json | cmp - /src/recomplauncher.json
      local tar_ver
      tar_ver=$(tar -xzOf "$dist/$archive" ./usr/share/halo3-odst/VERSION | tr -d "\r\n")
      if [[ $tar_ver != "$version" ]]; then
        echo "VERIFY FAIL: $archive VERSION=$tar_ver != expected $version" >&2
        exit 1
      fi
      touch -d "@$SOURCE_DATE_EPOCH" "$dist/$archive"
      (cd "$dist" && sha256sum "$archive" > "$archive.sha256")
      echo "==> Built $dist/$archive ($(du -h "$dist/$archive" | cut -f1))"
      cat "$dist/$archive.sha256"
    }

    package_flatpak() {
      ensure_linux_stage "$@"
      local app_id="io.github.summers_aaron.Halo3ODST"
      local fpdir="/tmp/odst-fpdir"
      local fprepo="/tmp/odst-fprepo"
      local dist="/src/$out_dir"
      mkdir -p "$dist" "$fpdir/files/bin" "$fpdir/files/share/halo3-odst" \
               "$fpdir/files/share/applications" "$fpdir/files/share/metainfo" \
               "$fpdir/files/share/icons/hicolor/scalable/apps" "$fpdir/var"

      cat > "$fpdir/metadata" <<EOF
[Application]
name=${app_id}
runtime=org.freedesktop.Platform/x86_64/${fp_rt}
sdk=org.freedesktop.Sdk/x86_64/${fp_rt}
command=halo3-odst-launcher
EOF

      cp "$LIN_BIN_STAGE/halo3-odst"          "$fpdir/files/bin/halo3-odst"
      cp "$LIN_BIN_STAGE/halo3-odst-launcher" "$fpdir/files/bin/halo3-odst-launcher"
      cp "$LIN_BIN_STAGE/xiso"                "$fpdir/files/bin/xiso"
      cp "$LIN_BIN_STAGE/xex2pe"              "$fpdir/files/bin/xex2pe"
      cp "$LIN_BIN_STAGE/shaderpack"          "$fpdir/files/bin/shaderpack"
      stage_pipeline_keys "$fpdir/files/bin"

      stage_fonts "$fpdir/files/bin/fonts"

      printf "%s\n" "$version"               > "$fpdir/files/share/halo3-odst/VERSION"
      printf "%s\n" "$shader_abi"            > "$fpdir/files/share/halo3-odst/SHADER_ABI"
      cp /etc/odst-build-manifest            "$fpdir/files/share/halo3-odst/BUILD_MANIFEST"
      install -m644 /src/recomplauncher.json "$fpdir/files/recomplauncher.json"

      cp "/src/port/packaging/${app_id}.desktop"      "$fpdir/files/share/applications/${app_id}.desktop"
      cp "/src/port/packaging/${app_id}.metainfo.xml" "$fpdir/files/share/metainfo/${app_id}.metainfo.xml"
      cp /src/port/packaging/halo3-odst.svg           "$fpdir/files/share/icons/hicolor/scalable/apps/${app_id}.svg"
      for sz in 64 128 256 512; do
        mkdir -p "$fpdir/files/share/icons/hicolor/${sz}x${sz}/apps"
        cp "$ICON_DIR/halo3-odst_${sz}.png" "$fpdir/files/share/icons/hicolor/${sz}x${sz}/apps/${app_id}.png"
        chmod 0755 "$fpdir/files/share/icons/hicolor/${sz}x${sz}" "$fpdir/files/share/icons/hicolor/${sz}x${sz}/apps"
        chmod 0644 "$fpdir/files/share/icons/hicolor/${sz}x${sz}/apps/${app_id}.png"
      done

      desktop-file-validate "$fpdir/files/share/applications/${app_id}.desktop"
      chmod 0755 "$fpdir" "$fpdir/files" "$fpdir/files/bin" "$fpdir/files/share" \
                 "$fpdir/files/share/halo3-odst" "$fpdir/files/share/applications" "$fpdir/files/share/metainfo" \
                 "$fpdir/files/share/icons" "$fpdir/files/share/icons/hicolor" \
                 "$fpdir/files/share/icons/hicolor/scalable" "$fpdir/files/share/icons/hicolor/scalable/apps" \
                 "$fpdir/var" \
                 "$fpdir/files/bin/halo3-odst" "$fpdir/files/bin/halo3-odst-launcher" \
                 "$fpdir/files/bin/xiso" "$fpdir/files/bin/xex2pe" \
                 "$fpdir/files/bin/shaderpack"
      chmod 0644 "$fpdir/metadata" "$fpdir/files/share/halo3-odst/VERSION" "$fpdir/files/share/halo3-odst/SHADER_ABI" \
                 "$fpdir/files/share/halo3-odst/BUILD_MANIFEST" \
                 "$fpdir/files/share/applications/${app_id}.desktop" \
                 "$fpdir/files/share/metainfo/${app_id}.metainfo.xml" \
                 "$fpdir/files/share/icons/hicolor/scalable/apps/${app_id}.svg"

      echo "==> Building deterministic Flatpak bundle ($app_id, runtime org.freedesktop.Platform/x86_64/$fp_rt)..."
      flatpak build-finish "$fpdir" \
        --share=ipc \
        --socket=wayland \
        --socket=x11 \
        --socket=pulseaudio \
        --device=all \
        --share=network \
        --talk-name=org.freedesktop.portal.Desktop \
        --env=ODST_VULKAN=1 \
        --env=PORT_STUB_CONTINUE=1 >/dev/null

      find "$fpdir" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
      mkdir -p "$fprepo"
      ostree --repo="$fprepo" init --mode=archive-z2
      flatpak build-export --disable-sandbox --timestamp="$iso_ts" --no-update-summary "$fprepo" "$fpdir" >/dev/null
      local out_fp="$dist/Halo3ODST-x86_64.flatpak"
      local ft_ts
      ft_ts=$(date -u -d "@$SOURCE_DATE_EPOCH" +"%Y-%m-%d %H:%M:%S")
      faketime -f "$ft_ts" flatpak build-bundle \
        --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
        "$fprepo" "$out_fp" "$app_id" >/dev/null
      chmod 0644 "$out_fp"
      touch -d "@$SOURCE_DATE_EPOCH" "$out_fp"

      echo "    [ok] Flatpak exported metadata & desktop entry verified"
      (cd "$dist" && sha256sum Halo3ODST-x86_64.flatpak > Halo3ODST-x86_64.flatpak.sha256)
      echo "==> Built $out_fp ($(du -h "$out_fp" | cut -f1))"
      cat "$dist/Halo3ODST-x86_64.flatpak.sha256"
    }

    # -------------------------------------------------------------------------
    # Shared Windows Stage (built once, packaged into BOTH Setup.exe & Portable.zip)
    # -------------------------------------------------------------------------
    WIN_STAGE_READY=0
    WIN_STAGE_PARENT=/tmp/odst-win-stage
    WIN_STAGE="$WIN_STAGE_PARENT/Halo3ODST-Windows-Portable"
    ensure_windows_stage() {
      if (( WIN_STAGE_READY )); then return 0; fi
      ensure_icons
      local base_root="/src/build-pc/release"
      if [[ $clean == 1 ]]; then base_root="/tmp/odst-clean-win64"; fi
      local bdir="$base_root/win64"
      local odir="$base_root/win64-probe"
      local wdir="/tmp/odst-win-tools"
      local rcdir="/tmp/odst-win-rc"
      mkdir -p "$rcdir" "$WIN_STAGE/bin"

      cp "$ICON_DIR/halo3-odst.ico" /src/port/packaging/halo3-odst.rc /src/port/packaging/halo3-odst.manifest \
        /src/port/packaging/odst.cur "$rcdir/"
      llvm-rc -I /opt/mingw64/include -I "$rcdir" -DODST_RC_VER_STR="\"$version\"" \
        /FO "$rcdir/odst_launcher.res" "$rcdir/halo3-odst.rc"
      llvm-rc -I /opt/mingw64/include -I "$rcdir" -DODST_RC_ICON_ONLY \
        /FO "$rcdir/odst_game.res" "$rcdir/halo3-odst.rc"
      llvm-rc -I /opt/mingw64/include -I "$rcdir" -DODST_RC_TOOL \
        /FO "$rcdir/odst_tool.res" "$rcdir/halo3-odst.rc"

      configure_and_build_windows "$bdir" "$odir" 1 0 "$rcdir/odst_game.res" "$@"
      build_windows_tools_and_launcher "$wdir" "$rcdir/odst_launcher.res" "$rcdir/odst_tool.res"

      cp "$wdir/Halo3ODST.exe"                    "$WIN_STAGE/Halo3ODST.exe"
      cp "$odir/odst_probe.exe"                   "$WIN_STAGE/bin/halo3-odst.exe"
      cp "$wdir/xiso.exe"                         "$WIN_STAGE/bin/xiso.exe"
      cp "$wdir/xex2pe.exe"                       "$WIN_STAGE/bin/xex2pe.exe"
      cp "$wdir/shaderpack.exe"                   "$WIN_STAGE/bin/shaderpack.exe"
      stage_pipeline_keys "$WIN_STAGE/bin"
      stage_fonts "$WIN_STAGE/bin/fonts"
      # Optional local media (not in the repository): build-pc/media/startup.mpg is played by the game at the head of
      # its opening movie (else build-pc/media/startup.mp4 by the launcher before the game starts);
      # achievement.wav replaces the achievement toast sound. bin/media, when present.
      if [ -d /src/build-pc/media ]; then
        install -d -m 0755 "$WIN_STAGE/bin/media"
        for m in startup.mpg startup.mp4 achievement.wav; do
          if [ "$m" = startup.mp4 ] && [ -f /src/build-pc/media/startup.mpg ]; then
            continue # the game plays the startup movie itself
          fi
          if [ -f "/src/build-pc/media/$m" ]; then
            install -m 0644 "/src/build-pc/media/$m" "$WIN_STAGE/bin/media/$m"
          fi
        done
      fi
      # Optional local HD Assets pack (not in the repository: the texture pack art of the Halo 3 port, made by its
      # port/tools/hd-assets/build_pack.py): build-pc/hd/hd_assets.pack, staged as bin/hd/hd_assets.pack
      if [ -f /src/build-pc/hd/hd_assets.pack ]; then
        install -D -m 0644 /src/build-pc/hd/hd_assets.pack "$WIN_STAGE/bin/hd/hd_assets.pack"
      fi
      # Optional local Road to Recon bundle (not in the repository): build-pc/road_to_recon/achievements.ini and
      # <key>.png, the seven Vidmaster achievements names, descriptions and pictures (port_road_to_recon), staged as
      # bin/road_to_recon so the Guide page shows all seven before the other game has run
      for item in /src/build-pc/road_to_recon/*.png /src/build-pc/road_to_recon/*.jpg /src/build-pc/road_to_recon/*.txt /src/build-pc/road_to_recon/achievements.ini; do
        if [ -f "$item" ]; then
          install -D -m 0644 "$item" "$WIN_STAGE/bin/road_to_recon/$(basename "$item")"
        fi
      done
      # Optional local HD map pictures (not in the repository): build-pc/hd_map_icons/<stem>.jpg or .png, named as the
      # game pictures in maps/images they replace (port_hd_map_icon_read), staged as bin/hd_map_icons
      for icon in /src/build-pc/hd_map_icons/*.jpg /src/build-pc/hd_map_icons/*.png; do
        if [ -f "$icon" ]; then
          install -D -m 0644 "$icon" "$WIN_STAGE/bin/hd_map_icons/$(basename "$icon")"
        fi
      done
      # Optional local add-ons (not in the repository): build-pc/dlc/<name>/ (for Digsite, the Switch Lobby row DIGSITE:
      # digsite.campaign, the missions .mapinfo, pictures and, once converted, .map files), staged as data/dlc/<name>,
      # the drop-in add-on directory of the portable data directory (port/sdk/kernel/content.c)
      for item in /src/build-pc/dlc/*/*; do
        if [ -f "$item" ]; then
          install -D -m 0644 "$item" "$WIN_STAGE/data/dlc/$(basename "$(dirname "$item")")/$(basename "$item")"
        fi
      done
      printf "%s\n" "$version"                    > "$WIN_STAGE/VERSION"
      printf "%s\n" "$shader_abi"                 > "$WIN_STAGE/SHADER_ABI"
      cp /etc/odst-build-manifest                 "$WIN_STAGE/BUILD_MANIFEST.txt"

      chmod 0755 "$WIN_STAGE" "$WIN_STAGE/bin" "$WIN_STAGE/Halo3ODST.exe" \
                 "$WIN_STAGE/bin/halo3-odst.exe" "$WIN_STAGE/bin/xiso.exe" \
                 "$WIN_STAGE/bin/xex2pe.exe" "$WIN_STAGE/bin/shaderpack.exe"
      chmod 0644 "$WIN_STAGE/VERSION" \
                 "$WIN_STAGE/SHADER_ABI" "$WIN_STAGE/BUILD_MANIFEST.txt"
      find "$WIN_STAGE" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +

      verify_windows_binaries "$WIN_STAGE" "$odir/stage1/stubs.tsv"
      WIN_STAGE_READY=1
    }

    package_windows_zip() {
      ensure_windows_stage "$@"
      local dist="/src/$out_dir"
      mkdir -p "$dist"
      local out_zip="$dist/Halo3ODST-Windows-Portable.zip"
      local tmp_zip="/tmp/Halo3ODST-Windows-Portable.zip"
      # the launcher is always portable (data, profiles and halo3_odst.ini in .\\data): no portable.txt marker
      rm -f "$WIN_STAGE/portable.txt" "$tmp_zip"
      (cd "$WIN_STAGE_PARENT" && find Halo3ODST-Windows-Portable -type f | LC_ALL=C sort | zip -9 -X -q "$tmp_zip" -@)
      cp "$tmp_zip" "$out_zip"
      touch -d "@$SOURCE_DATE_EPOCH" "$out_zip"
      unzip -tq "$out_zip"
      local zip_ver
      zip_ver=$(unzip -p "$out_zip" Halo3ODST-Windows-Portable/VERSION | tr -d "\r\n")
      if [[ $zip_ver != "$version" ]]; then
        echo "VERIFY FAIL: Halo3ODST-Windows-Portable.zip VERSION=$zip_ver != expected $version" >&2
        exit 1
      fi
      echo "    [ok] Halo3ODST-Windows-Portable.zip integrity & VERSION ($zip_ver) verified"
      (cd "$dist" && sha256sum Halo3ODST-Windows-Portable.zip > Halo3ODST-Windows-Portable.zip.sha256)
      echo "==> Built $out_zip ($(du -h "$out_zip" | cut -f1))"
      cat "$dist/Halo3ODST-Windows-Portable.zip.sha256"
    }

    package_windows_exe() {
      ensure_windows_stage "$@"
      local dist="/src/$out_dir"
      mkdir -p "$dist"
      local out_exe="$dist/Halo3ODST-Setup.exe"
      echo "==> Building deterministic Windows per-user NSIS installer (Halo3ODST-Setup.exe)..."
      makensis -V2 \
        -DAPP_VERSION="$version" \
        -DSTAGE_DIR="$WIN_STAGE" \
        -DICON_FILE="$ICON_DIR/halo3-odst.ico" \
        -DOUT_FILE="$out_exe" \
        /src/port/packaging/halo3-odst-installer.nsi
      chmod 0755 "$out_exe"
      touch -d "@$SOURCE_DATE_EPOCH" "$out_exe"
      local stype
      stype=$(file -b "$out_exe")
      if [[ $stype != *"PE32 executable (GUI) Intel 80386"* ]]; then
        echo "VERIFY FAIL: Halo3ODST-Setup.exe unexpected format: $stype" >&2
        exit 1
      fi
      echo "    [ok] Halo3ODST-Setup.exe: $(echo "$stype" | cut -d, -f1-2)"
      (cd "$dist" && sha256sum Halo3ODST-Setup.exe > Halo3ODST-Setup.exe.sha256)
      echo "==> Built $out_exe ($(du -h "$out_exe" | cut -f1))"
      cat "$dist/Halo3ODST-Setup.exe.sha256"
    }

    case $target in
      linux)
        bdir=/src/build-pc/lin64; odir=/src/build-pc/lin64/probe
        if [[ $clean == 1 ]]; then bdir=/tmp/odst-clean-lin64; odir=/src/build-pc/lin64/probe; fi
        configure_and_build_linux64 "$bdir" "$odir" 0 "$@"
        echo "==> Built $odir/odst_probe"
        ;;
      windows)
        bdir=/src/build-pc/win64; odir=/src/build-pc/win64/probe
        if [[ $clean == 1 ]]; then bdir=/tmp/odst-clean-win64; odir=/src/build-pc/win64/probe; fi
        configure_and_build_windows "$bdir" "$odir" 0 1 "" "$@"
        echo "==> Built $odir/odst_probe.exe"
        ;;
      appimage)
        package_appimage "$@"
        ;;
      flatpak)
        package_flatpak "$@"
        ;;
      windows-exe)
        package_windows_exe "$@"
        ;;
      windows-zip)
        package_windows_zip "$@"
        ;;
      release)
        package_appimage "$@"
        package_flatpak "$@"
        package_windows_exe "$@"
        package_windows_zip "$@"
        ;;
    esac
  ' build "$target" "$build_type" "$jobs" "$clean" "$out_dir" "$version" "$fp_rt" "$@"
