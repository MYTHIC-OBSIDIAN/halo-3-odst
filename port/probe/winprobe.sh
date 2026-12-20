#!/usr/bin/env bash
# port/probe/winprobe.sh: cross-link the playable 0-stub Windows PE (x86_64 or i686) odst_probe.exe
# from a configured build-pc/win64 (or win) tree + port/probe/extra.
#
# Prerequisites:
#   cmake -S port/build -B build-pc/win64 -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=port/build/toolchains/x86_64-windows-msvc.cmake
#   ninja -C build-pc/win64
#
# Output: ${WINPROBE_OUT:-build-pc/win64/probe}/odst_probe.exe
set -euo pipefail
script_dir=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$script_dir/../.." && pwd)
tree=${WINPROBE_TREE:-$repo}
build=${WINPROBE_BUILD:-$repo/build-pc/win64}
src=${WINPROBE_SRC:-$repo/port/probe}
here=${WINPROBE_OUT:-$build/probe}
out=$here/stage1
jobs=${WINPROBE_JOBS:-8}
proc=$(sed -n 's/^CMAKE_SYSTEM_PROCESSOR:[A-Z]*=//p' "$build/CMakeCache.txt")
arch=i686
if [ "$proc" = x86_64 ] || grep -q 'x86_64-windows-msvc' "$build/CMakeCache.txt" || \
   grep -q -- '--target=x86_64-' "$build/build.ninja"; then
  arch=x86_64
fi
if [ "$arch" = x86_64 ]; then
  target=x86_64-pc-windows-msvc
else
  target=i686-pc-windows-msvc
fi
mkdir -p "$out" "$here/obj"

# Locate mingw-w64 runtime libs matching the target architecture.
if [ "$arch" = x86_64 ]; then
  mingw=${MINGW64_LIB:-}
  if [ -z "$mingw" ]; then
    for d in \
      /opt/mingw64/lib \
      /usr/x86_64-w64-mingw32/sys-root/mingw/lib \
      /usr/x86_64-w64-mingw32/lib \
      /usr/lib/x86_64-w64-mingw32; do
      if [ -f "$d/libmsvcrt.a" ]; then mingw=$d; break; fi
    done
  fi
  [ -n "$mingw" ] && [ -f "$mingw/libmsvcrt.a" ] || {
    echo "winprobe: 64-bit libmsvcrt.a not found (install mingw64-crt / gcc-mingw-w64-x86-64 or set MINGW64_LIB)" >&2
    exit 1
  }
else
  mingw=${MINGW_LIB:-}
  if [ -z "$mingw" ]; then
    for d in \
      /opt/mingw32/lib \
      /usr/i686-w64-mingw32/sys-root/mingw/lib \
      /usr/i686-w64-mingw32/lib \
      /usr/lib/i686-w64-mingw32; do
      if [ -f "$d/libmsvcrt.a" ]; then mingw=$d; break; fi
    done
  fi
  [ -n "$mingw" ] && [ -f "$mingw/libmsvcrt.a" ] || {
    echo "winprobe: 32-bit libmsvcrt.a not found (install mingw32-crt / gcc-mingw-w64-i686 or set MINGW_LIB)" >&2
    exit 1
  }
fi

cd "$build"

block_of() { awk -v key="build $1:" 'index($0, key) == 1 { on = 1; next } on && /^build / { exit } on { print }' build.ninja; }

is_release=0
if grep -qE '^(CMAKE_BUILD_TYPE:STRING=Release|ODST_RELEASE_BUILD:BOOL=ON)$' "$build/CMakeCache.txt" 2>/dev/null; then
  is_release=1
fi
has_dev_extra=0
if [ "$is_release" = 0 ] && [ -f "$src/extra/sim_scenario.cpp" ] && [ -f "$src/ipc/hooks.cmake" ]; then
  has_dev_extra=1
fi

# 1. Dev x64 probe injects Firefight AI actions at the same game tick as Linux.
game_rel=CMakeFiles/halo3_game.dir$tree/src/blamlibxbox/game.cpp.obj
if [ "$arch" = x86_64 ] && [ "$has_dev_extra" = 1 ]; then
  mkdir -p "$here/ipc"
  cmake -Drepo="$tree" -Dout="$here/ipc" -Dfirefight_only=ON -P "$src/ipc/hooks.cmake"
  block=$(block_of "$game_rel")
  [ -n "$block" ] || { echo "winprobe: missing game.cpp recipe" >&2; exit 1; }
  game_flags=$(printf '%s\n' "$block" | sed -nE 's/^  (DEFINES|INCLUDES|FLAGS) = //p' | tr '\n' ' ')
  eval "clang++ --target=$target $game_flags -iquote '$tree/src/blamlibxbox' -c '$here/ipc/game.cpp' -o '$here/obj/game.cpp.obj'"
fi

# 2. Probe-only objects (extra/*.cpp), compiled like particle_system.cpp.
block=$(block_of "CMakeFiles/halo3_game.dir$tree/src/blamlibxbox/particle_system.cpp.obj")
get() { printf '%s\n' "$block" | sed -n "s/^  $1 = //p"; }
extra_defines=$(get DEFINES)
extra_includes=$(get INCLUDES)
extra_flags=$(get FLAGS)
extra_defs=
has_dev=0
if [ "$is_release" = 1 ]; then
  extra_defs="-DODST_RELEASE_BUILD=1"
elif [ "$arch" = x86_64 ] && grep -q '^HALO3_DEV_MODE:BOOL=ON$' "$build/CMakeCache.txt" 2>/dev/null &&
     [ -d "$repo/port/dev" ] && [ -d "$repo/third_party/imgui" ]; then
  has_dev=1
  extra_defs="-DHALO3_DEV_MODE=1 -DHALO3_TITLE_ODST=1"
fi
deps_stale() {
  local obj=$1 dep=$2 f
  [ ! -f "$obj" ] || [ ! -f "$dep" ] && return 0
  while IFS= read -r f; do
    [ -n "$f" ] && { [ ! -f "$f" ] || [ "$f" -nt "$obj" ]; } && return 0
  done < <(awk '{ sub(/^[^:]*:[ \t]*/, ""); gsub(/\\$/, ""); for (i = 1; i <= NF; i++) print $i }' "$dep")
  return 1
}
if [ -f "$src/extra/halo-3-odst.svg" ]; then
  logo_png=$here/odst_hd_logo.png
  if [ ! -f "$logo_png" ] || [ "$src/extra/halo-3-odst.svg" -nt "$logo_png" ]; then
    echo "winprobe: rasterize halo-3-odst.svg -> odst_hd_logo.png (2048x512)"
    if command -v rsvg-convert >/dev/null 2>&1; then
      rsvg-convert -w 2048 -h 512 "$src/extra/halo-3-odst.svg" -o "$logo_png"
    elif command -v inkscape >/dev/null 2>&1; then
      inkscape "$src/extra/halo-3-odst.svg" --export-type=png --export-width=2048 --export-height=512 --export-background-opacity=0 --export-filename="$logo_png"
    else
      echo "winprobe: need rsvg-convert or inkscape to rasterize halo-3-odst.svg" >&2
      exit 1
    fi
  fi
fi
if [ -f "$src/extra/bungie-logo.svg" ]; then
  bungie_png=$here/bungie_hd_logo.png
  if [ ! -f "$bungie_png" ] || [ "$src/extra/bungie-logo.svg" -nt "$bungie_png" ] || [ "$0" -nt "$bungie_png" ]; then
    echo "winprobe: rasterize bungie-logo.svg -> bungie_hd_logo.png (992x384)"
    bungie_svg=$here/bungie_hd_logo_framed.svg
    sed -e 's/width="1000" height="291\.3"/width="992" height="384" style="color:#ffffff" preserveAspectRatio="none"/' \
        -e 's/viewBox="0 0 1000 291\.3"/viewBox="-0.4923 -7.5488 971.8799 377.5848"/' \
        "$src/extra/bungie-logo.svg" > "$bungie_svg"
    if command -v rsvg-convert >/dev/null 2>&1; then
      rsvg-convert -w 992 -h 384 "$bungie_svg" -o "$bungie_png"
    elif command -v inkscape >/dev/null 2>&1; then
      inkscape "$bungie_svg" --export-type=png --export-width=992 --export-height=384 --export-background-opacity=0 --export-filename="$bungie_png"
    else
      echo "winprobe: need rsvg-convert or inkscape to rasterize bungie-logo.svg" >&2
      exit 1
    fi
  fi
fi
for si_expr in neutral happy skeptical blinking; do
  si_svg=$src/extra/superintendent-$si_expr.svg
  if [ -f "$si_svg" ]; then
    si_png=$here/superintendent_$si_expr.png
    if [ ! -f "$si_png" ] || [ "$si_svg" -nt "$si_png" ]; then
      echo "winprobe: rasterize superintendent-$si_expr.svg -> superintendent_$si_expr.png (540x540)"
      if command -v rsvg-convert >/dev/null 2>&1; then
        rsvg-convert -w 540 -h 540 "$si_svg" -o "$si_png"
      elif command -v inkscape >/dev/null 2>&1; then
        inkscape "$si_svg" --export-type=png --export-width=540 --export-height=540 --export-background-opacity=0 --export-filename="$si_png"
      else
        echo "winprobe: need rsvg-convert or inkscape to rasterize superintendent-$si_expr.svg" >&2
        exit 1
      fi
    fi
  fi
done
compile_extra_one() {
  local unit=$1
  local name obj
  name=$(basename "$unit")
  obj=$here/obj/extra_$name.obj
  if [ ! "$obj" -nt "$unit" ] || deps_stale "$obj" "$obj.d" ||
     [ "$(cat "$obj.defs" 2>/dev/null)" != "$extra_defs $extra_flags" ]; then
    echo "winprobe: compile extra $name"
    eval "clang++ --target=$target $extra_defines $extra_defs $extra_includes $extra_flags -include '$repo/port/sdk/runtime/port_abi.h' -iquote '$repo/port/sdk' --embed-dir='$here' -MMD -MF '$obj.d' -c '$unit' -o '$obj'"
    printf '%s\n' "$extra_defs $extra_flags" > "$obj.defs"
  fi
}
pids=()
: > "$out/extra.txt"
ms_extra_srcs=("$src"/extra/*.cpp)
if [ "$has_dev" = 1 ]; then
  ms_extra_srcs+=("$repo"/port/dev/game/*.cpp)
fi
for unit in "${ms_extra_srcs[@]}"; do
  [ -e "$unit" ] || continue
  if [ "$has_dev_extra" = 0 ]; then
    case $(basename "$unit") in
      test_ipc_common.cpp|odst_test_ipc.cpp|odst_campaign_bot.cpp|sim_*.cpp) continue ;;
    esac
  fi
  compile_extra_one "$unit" &
  pids+=($!)
  if [ "${#pids[@]}" -ge "$jobs" ]; then
    wait "${pids[0]}"
    pids=("${pids[@]:1}")
  fi
  echo "$here/obj/extra_$(basename "$unit").obj" >> "$out/extra.txt"
done
if [ "$has_dev_extra" = 0 ]; then
  cat > "$out/sim_noop.cpp" <<'EOF'
void port_sim_scenario_tick(long, float) {}
extern "C" bool h3_ipc_active = false;
EOF
  compile_extra_one "$out/sim_noop.cpp"
  echo "$here/obj/extra_sim_noop.cpp.obj" >> "$out/extra.txt"
fi
for pid in "${pids[@]}"; do
  wait "$pid"
done

# Dev-only Host-ABI ImGui studio overlay (excluded from Release builds).
if [ "$has_dev" = 1 ]; then
  mingw_inc="$(dirname "$mingw")/include"
  [ -d "$mingw_inc" ] || mingw_inc=/usr/x86_64-w64-mingw32/include
  dev_host_flags="-std=c++17 -O2 -mno-stack-arg-probe -fno-exceptions -fno-rtti -fno-threadsafe-statics -DHALO3_DEV_MODE=1 -DHALO3_TITLE_ODST=1 -DHALO3_64BIT=1 -DIMGUI_DISABLE_TIME_FUNCTIONS -DIMGUI_DISABLE_WIN32_FUNCTIONS -D__USE_MINGW_ANSI_STDIO=0 -D_CRT_SECURE_NO_WARNINGS -isystem '$mingw_inc' -include '$repo/port/sdk/runtime/port_abi.h' -I'$repo/third_party/imgui'"
  dev_pids=()
  for unit in "$repo"/port/dev/ui/*.cpp "$repo"/third_party/imgui/*.cpp; do
    [ -e "$unit" ] || continue
    dname=$(basename "$unit")
    dobj=$here/obj/dev_host_$dname.obj
    if [ ! "$dobj" -nt "$unit" ] || deps_stale "$dobj" "$dobj.d" ||
       [ "$(cat "$dobj.defs" 2>/dev/null)" != "$dev_host_flags" ]; then
      (
        echo "winprobe: compile dev-host $dname"
        eval "CCACHE_DISABLE=1 clang++ --target=x86_64-w64-windows-gnu $dev_host_flags -MMD -MF '$dobj.d' -c '$unit' -o '$dobj'"
        printf '%s\n' "$dev_host_flags" > "$dobj.defs"
      ) &
      dev_pids+=($!)
      if [ "${#dev_pids[@]}" -ge "$jobs" ]; then
        wait "${dev_pids[0]}"
        dev_pids=("${dev_pids[@]:1}")
      fi
    fi
    echo "$dobj" >> "$out/extra.txt"
  done
  for pid in "${dev_pids[@]}"; do
    wait "$pid"
  done
fi

# 3. Direct 0-filler, 0-stub final link with empty poison-table metadata for stub_report.c.
if [ "$arch" = x86_64 ] && [ "$has_dev_extra" = 1 ]; then
  awk -v old="$build/$game_rel" -v new="$here/obj/game.cpp.obj" \
    '$0 == old { print new; replaced++; next } { print } END { if (replaced != 1) exit 1 }' \
    "$out/extra.txt" "$build/stage1/objects.txt" > "$out/objects.txt"
else
  cat "$out/extra.txt" "$build/stage1/objects.txt" > "$out/objects.txt"
fi
objects=$out/objects.txt
cat > "$out/no_stubs.c" <<'EOF'
#include "runtime/port_runtime.h"
const port_poisoned_datum port_poison_table[1] = { { 0, 0, 0 } };
const __SIZE_TYPE__ port_poison_count = 0;
EOF
clang --target=$target -c "$out/no_stubs.c" -I"$repo/port/sdk" -o "$out/stubs.obj"
printf 'kind\tname\n' > "$out/stubs.tsv"

dbg_flags=(/debug)
if [ "${WINPROBE_DEBUG:-1}" = 0 ]; then
  dbg_flags=(/Brepro)
fi
opt_level=2
if grep -q '^CMAKE_BUILD_TYPE:STRING=Release$' "$build/CMakeCache.txt" 2>/dev/null; then
  opt_level=3
fi
lto_flags=()
if [ -s "$build/stage1/objects.txt" ] && grep -q 'LLVM.*bitcode' < <(file -f "$build/stage1/objects.txt" 2>/dev/null); then
  lto_flags=(/opt:lldlto="$opt_level" /opt:lldltojobs="$jobs" /lldltocache:"$build/stage1/lto-cache")
fi
res_args=()
[ -n "${WINPROBE_RES:-}" ] && [ -f "$WINPROBE_RES" ] && res_args=("$WINPROBE_RES")
if [ "$arch" = x86_64 ]; then
  lld-link /nologo /machine:x64 /subsystem:console /entry:port_entry /nodefaultlib /demangle:no \
    /force:multiple /base:0x00400000 /dynamicbase:no /highentropyva:no "${dbg_flags[@]}" "${lto_flags[@]}" \
    /out:"$here/odst_probe.exe" @"$objects" "$out/stubs.obj" "${res_args[@]}" /map:"$out/odst.map" \
    "$mingw/libmsvcrt.a" "$mingw/libmingwex.a" "$mingw/libkernel32.a" > "$out/link.log" 2>&1 \
    || { tail -40 "$out/link.log"; exit 1; }
else
  lld-link /nologo /machine:x86 /subsystem:console /entry:port_entry /nodefaultlib /safeseh:no /demangle:no \
    /force:multiple /largeaddressaware "${dbg_flags[@]}" "${lto_flags[@]}" /out:"$here/odst_probe.exe" \
    @"$objects" "$out/stubs.obj" "${res_args[@]}" /map:"$out/odst.map" \
    "$mingw/libmsvcrt.a" "$mingw/libmingwex.a" "$mingw/libkernel32.a" > "$out/link.log" 2>&1 \
    || { tail -40 "$out/link.log"; exit 1; }
fi
echo "winprobe: $here/odst_probe.exe ($arch, 0 fillers, 0 stubs)"
