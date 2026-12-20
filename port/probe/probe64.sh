#!/usr/bin/env bash
# port/probe/probe64.sh: native 64-bit (x86_64) Linux probe link -> tmp/probe64/odst_probe.
# Reads stage-1 src/ + include/ objects from build-pc/lin64 and adds port/probe/extra.
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
psrc=$repo/port/probe
build=${PROBE64_BUILD:-$repo/build-pc/lin64}
probe=${PROBE64_OUT:-$repo/tmp/probe64}
out=$probe/stage1
ms_map=$repo/port/sdk/runtime/ms_libc_linux64.map
jobs=${PROBE64_JOBS:-8}
mkdir -p "$out" "$probe/obj" "$probe/elf"
cd "$build"

is_release=0
if grep -qE '^(CMAKE_BUILD_TYPE:STRING=Release|ODST_RELEASE_BUILD:BOOL=ON)$' "$build/CMakeCache.txt" 2>/dev/null; then
  is_release=1
fi
has_dev_extra=0
if [ "$is_release" = 0 ] && [ -f "$psrc/extra/sim_scenario.cpp" ]; then
  has_dev_extra=1
fi

# The IPC hooks share the original tick, string ID loading and frame dump paths (dev builds only).
has_ipc=0
if [ "$has_dev_extra" = 1 ] && [ -f "$psrc/extra/test_ipc_common.cpp" ] && [ -f "$psrc/ipc/hooks.cmake" ]; then
  has_ipc=1
  ipc_src=$probe/ipc
  mkdir -p "$ipc_src"
  cmake -Drepo="$repo" -Dout="$ipc_src" -P "$psrc/ipc/hooks.cmake"
fi

opt_level=2
if grep -q '^CMAKE_BUILD_TYPE:STRING=Release$' "$build/CMakeCache.txt" 2>/dev/null; then
  opt_level=3
fi
has_bitcode=0
if [ -s "$build/stage1/objects.txt" ] && grep -q 'LLVM.*bitcode' < <(file -f "$build/stage1/objects.txt" 2>/dev/null); then
  has_bitcode=1
fi

# 1. IPC hook wrappers + optional -O0 bisection overrides (PROBE_O0_UNITS=<extended regex over src/-relative paths>).
#    Normal builds use stage-1's src/ and include/ objects directly without recompiling overrides.
: > "$out/subst.txt"
: > "$out/subst-raw.txt"
o0=${PROBE_O0_UNITS:-}
{ if [ "$has_ipc" = 1 ]; then echo blamlibxbox/game.cpp; fi
  [ -z "$o0" ] || grep -o "^build CMakeFiles/halo3_game.dir$repo/src/[^:]*\.cpp\.o:" build.ninja \
    | sed "s|^build CMakeFiles/halo3_game.dir$repo/src/||; s|\.o:\$||" | grep -E "$o0" || true; } | sort -u > "$out/units.txt"
while IFS= read -r rel <&3; do
  orig=$repo/src/$rel
  src=$orig
  if [ "$has_ipc" = 1 ]; then
    case $rel in
      blamlibxbox/game.cpp) src=$ipc_src/game.cpp ;;
    esac
  fi
  objrel=CMakeFiles/halo3_game.dir$repo/src/$rel.o
  block=$(awk -v key="build $objrel:" 'index($0, key) == 1 { on = 1; next } on && /^build / { exit } on { print }' build.ninja)
  [ -n "$block" ] || { echo "probe64: no build block for $rel" >&2; exit 1; }
  get() { printf '%s\n' "$block" | sed -n "s/^  $1 = //p"; }
  obj=$probe/obj/$rel.o elf=$probe/elf/$rel.o optimize=
  if [ -n "$o0" ] && printf '%s\n' "$rel" | grep -qE "$o0"; then obj=$probe/obj-O0/$rel.o elf=$probe/elf-O0/$rel.o optimize=" -O0"; fi
  mkdir -p "$(dirname "$obj")" "$(dirname "$elf")"
  recipe="$src$optimize $(get FLAGS)"
  if [ ! "$obj" -nt "$src" ] || [ "$(cat "$obj.recipe" 2>/dev/null)" != "$recipe" ] ||
     [[ $rel == blamlibxbox/game.cpp && $psrc/ipc/hooks.h -nt $obj ]] ||
     [ "$(find "$repo/include" "$repo/port/sdk/include" "$repo/port/sdk/xbox-api/include" -newer "$obj" -name '*.h' | head -1)" ]; then
    echo "probe64: compile $rel${optimize:+ ($optimize)}"
    eval "clang++ --target=x86_64-linux-gnu $(get DEFINES) -iquote $(dirname "$orig") $(get INCLUDES) $(get FLAGS)$optimize -c '$src' -o '$obj'"
    printf '%s\n' "$recipe" > "$obj.recipe"
  fi
  if [ "$has_bitcode" = 1 ]; then
    printf '%s\t%s\n' "$build/$objrel" "$obj" >> "$out/subst-raw.txt"
  else
    "$repo/port/build/elf-names.sh" "$obj" "$elf" "$ms_map"
    printf '%s\t%s\n' "$build/stage1/elf/${objrel#CMakeFiles/}" "$elf" >> "$out/subst.txt"
  fi
done 3< "$out/units.txt"
echo "probe64: $(wc -l < "$out/units.txt") overrides (src/ and include/ built directly by stage-1)"

# Probe-only objects (port/probe/extra/*.cpp).
ref=CMakeFiles/halo3_game.dir$repo/src/blamlibxbox/particle_system.cpp.o
block=$(awk -v key="build $ref:" 'index($0, key) == 1 { on = 1; next } on && /^build / { exit } on { print }' build.ninja)
get() { printf '%s\n' "$block" | sed -n "s/^  $1 = //p"; }
extra_defines=$(get DEFINES)
extra_includes=$(get INCLUDES)
extra_flags=$(get FLAGS)
extra_defs=
has_dev=0
if [ "$is_release" = 1 ]; then
  extra_defs="-DODST_RELEASE_BUILD=1"
elif grep -q '^HALO3_DEV_MODE:BOOL=ON$' "$build/CMakeCache.txt" 2>/dev/null && [ -d "$repo/port/dev" ] && [ -d "$repo/third_party/imgui" ]; then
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
if [ -f "$psrc/extra/halo-3-odst.svg" ]; then
  logo_png=$probe/odst_hd_logo.png
  if [ ! -f "$logo_png" ] || [ "$psrc/extra/halo-3-odst.svg" -nt "$logo_png" ]; then
    echo "probe64: rasterize halo-3-odst.svg -> odst_hd_logo.png (2048x512)"
    if command -v rsvg-convert >/dev/null 2>&1; then
      rsvg-convert -w 2048 -h 512 "$psrc/extra/halo-3-odst.svg" -o "$logo_png"
    elif command -v inkscape >/dev/null 2>&1; then
      inkscape "$psrc/extra/halo-3-odst.svg" --export-type=png --export-width=2048 --export-height=512 --export-background-opacity=0 --export-filename="$logo_png"
    else
      echo "probe64: need rsvg-convert or inkscape to rasterize halo-3-odst.svg" >&2
      exit 1
    fi
  fi
fi
if [ -f "$psrc/extra/bungie-logo.svg" ]; then
  bungie_png=$probe/bungie_hd_logo.png
  if [ ! -f "$bungie_png" ] || [ "$psrc/extra/bungie-logo.svg" -nt "$bungie_png" ] || [ "$0" -nt "$bungie_png" ]; then
    echo "probe64: rasterize bungie-logo.svg -> bungie_hd_logo.png (992x384)"
    bungie_svg=$probe/bungie_hd_logo_framed.svg
    sed -e 's/width="1000" height="291\.3"/width="992" height="384" style="color:#ffffff" preserveAspectRatio="none"/' \
        -e 's/viewBox="0 0 1000 291\.3"/viewBox="-0.4923 -7.5488 971.8799 377.5848"/' \
        "$psrc/extra/bungie-logo.svg" > "$bungie_svg"
    if command -v rsvg-convert >/dev/null 2>&1; then
      rsvg-convert -w 992 -h 384 "$bungie_svg" -o "$bungie_png"
    elif command -v inkscape >/dev/null 2>&1; then
      inkscape "$bungie_svg" --export-type=png --export-width=992 --export-height=384 --export-background-opacity=0 --export-filename="$bungie_png"
    else
      echo "probe64: need rsvg-convert or inkscape to rasterize bungie-logo.svg" >&2
      exit 1
    fi
  fi
fi
for si_expr in neutral happy skeptical blinking; do
  si_svg=$psrc/extra/superintendent-$si_expr.svg
  if [ -f "$si_svg" ]; then
    si_png=$probe/superintendent_$si_expr.png
    if [ ! -f "$si_png" ] || [ "$si_svg" -nt "$si_png" ]; then
      echo "probe64: rasterize superintendent-$si_expr.svg -> superintendent_$si_expr.png (540x540)"
      if command -v rsvg-convert >/dev/null 2>&1; then
        rsvg-convert -w 540 -h 540 "$si_svg" -o "$si_png"
      elif command -v inkscape >/dev/null 2>&1; then
        inkscape "$si_svg" --export-type=png --export-width=540 --export-height=540 --export-background-opacity=0 --export-filename="$si_png"
      else
        echo "probe64: need rsvg-convert or inkscape to rasterize superintendent-$si_expr.svg" >&2
        exit 1
      fi
    fi
  fi
done
compile_extra_one() {
  local src=$1
  local name obj elf
  name=$(basename "$src")
  obj=$probe/obj/extra_$name.o
  elf=$probe/elf/extra_$name.o
  if [ ! "$obj" -nt "$src" ] || deps_stale "$obj" "$obj.d" ||
     [ "$(cat "$obj.defs" 2>/dev/null)" != "$extra_defs $extra_flags" ]; then
    echo "probe64: compile extra $name"
    eval "clang++ --target=x86_64-linux-gnu $extra_defines $extra_defs $extra_includes $extra_flags -include '$repo/port/sdk/runtime/port_abi.h' -iquote '$repo/port/sdk' --embed-dir='$probe' -MMD -MF '$obj.d' -c '$src' -o '$obj'"
    printf '%s\n' "$extra_defs $extra_flags" > "$obj.defs"
  fi
  if [ "$has_bitcode" = 0 ]; then
    "$repo/port/build/elf-names.sh" "$obj" "$elf" "$ms_map"
  fi
}
pids=()
: > "$out/extra.txt"
: > "$out/extra-raw.txt"
ms_extra_srcs=("$psrc"/extra/*.cpp)
if [ "$has_dev" = 1 ]; then
  ms_extra_srcs+=("$repo"/port/dev/game/*.cpp)
fi
for src in "${ms_extra_srcs[@]}"; do
  [ -e "$src" ] || continue
  if [ "$has_dev_extra" = 0 ]; then
    case $(basename "$src") in
      test_ipc_common.cpp|odst_test_ipc.cpp|odst_campaign_bot.cpp|sim_*.cpp) continue ;;
    esac
  fi
  compile_extra_one "$src" &
  pids+=($!)
  if [ "${#pids[@]}" -ge "$jobs" ]; then
    wait "${pids[0]}"
    pids=("${pids[@]:1}")
  fi
  echo "$probe/obj/extra_$(basename "$src").o" >> "$out/extra-raw.txt"
  echo "$probe/elf/extra_$(basename "$src").o" >> "$out/extra.txt"
done
if [ "$has_dev_extra" = 0 ]; then
  cat > "$out/sim_noop.cpp" <<'EOF'
void port_sim_scenario_tick(long, float) {}
extern "C" bool h3_ipc_active = false;
EOF
  compile_extra_one "$out/sim_noop.cpp"
  echo "$probe/obj/extra_sim_noop.cpp.o" >> "$out/extra-raw.txt"
  echo "$probe/elf/extra_sim_noop.cpp.o" >> "$out/extra.txt"
fi
for pid in "${pids[@]}"; do
  wait "$pid"
done

# Host-side renderer hook and Unix socket server use the native Linux ABI and libc headers.
if [ "$has_ipc" = 1 ]; then
  for unit in port/data/string_id_map.cpp port/sdk/d3d/vulkan_device.cpp; do
    case $unit in
      port/data/*) group=halo3_data ;;
      *) group=halo3_gpu ;;
    esac
    objrel=CMakeFiles/$group.dir$repo/$unit.o
    block=$(awk -v key="build $objrel:" 'index($0,key)==1 {on=1;next} on && (/^$/ || /^build /) {exit} on {print}' build.ninja)
    [[ -n $block ]] || { echo "probe64: missing build flags for $unit" >&2; exit 1; }
    src=$ipc_src/${unit##*/}
    obj=$src.o
    if [[ ! $obj -nt $src || ! $obj -nt $build/$objrel || ! $obj -nt $psrc/ipc/hooks.h ]]; then
      echo "probe64: compile ${unit##*/} (IPC hook)"
      eval "clang++ --target=x86_64-linux-gnu $(get DEFINES) $(get INCLUDES) $(get FLAGS) -iquote '$(dirname "$repo/$unit")' -c '$src' -o '$obj'"
    fi
    printf '%s\t%s\n' "$build/$objrel" "$obj" >> "$out/subst-raw.txt"
    printf '%s\t%s\n' "$build/stage1/elf/${objrel#CMakeFiles/}" "$obj" >> "$out/subst.txt"
  done

  obj=$ipc_src/server.o
  if [ ! "$obj" -nt "$psrc/ipc/server.cpp" ] || deps_stale "$obj" "$obj.d"; then
    echo "probe64: compile ipc/server.cpp"
    clang++ --target=x86_64-linux-gnu -std=c++17 -O2 -g -mstackrealign -MMD -MF "$obj.d" -c "$psrc/ipc/server.cpp" -o "$obj"
  fi
  echo "$obj" >> "$out/extra.txt"
  echo "$obj" >> "$out/extra-raw.txt"
fi

# Dev-only Host-ABI ImGui studio overlay and odstdev server (excluded from Release builds).
if [ "$has_dev" = 1 ]; then
  dev_host=$probe/dev-host
  mkdir -p "$dev_host"
  dev_pids=()
  for src in "$repo"/port/dev/ui/*.cpp "$repo"/third_party/imgui/*.cpp; do
    [ -e "$src" ] || continue
    dname=$(basename "$src")
    dobj=$dev_host/$dname.o
    if [ ! "$dobj" -nt "$psrc/probe64.sh" ] || [ ! "$dobj" -nt "$src" ] || deps_stale "$dobj" "$dobj.d"; then
      (
        echo "probe64: compile dev-host $dname"
        clang++ --target=x86_64-linux-gnu -std=c++17 -O2 -g -fPIC -mstackrealign \
          -fno-exceptions -fno-rtti -fno-threadsafe-statics \
          -DHALO3_DEV_MODE=1 -DHALO3_TITLE_ODST=1 -DHALO3_64BIT=1 -DIMGUI_DISABLE_TIME_FUNCTIONS \
          -include "$repo/port/sdk/runtime/port_abi.h" \
          -I"$repo/third_party/imgui" \
          -MMD -MF "$dobj.d" -c "$src" -o "$dobj"
      ) &
      dev_pids+=($!)
      if [ "${#dev_pids[@]}" -ge "$jobs" ]; then
        wait "${dev_pids[0]}"
        dev_pids=("${dev_pids[@]:1}")
      fi
    fi
    echo "$dobj" >> "$out/extra.txt"
    echo "$dobj" >> "$out/extra-raw.txt"
  done
  for pid in "${dev_pids[@]}"; do
    wait "$pid"
  done
fi

printf '{\n  global: _IO_stdin_used;\n  local: *;\n};\n' > "$out/hide.ver"
stdcxx=()
if [ -f "$(clang++ --target=x86_64-linux-gnu -print-file-name=libstdc++.a)" ]; then
  stdcxx=(-static-libstdc++ -static-libgcc)
fi

lto_link_flags=()
if [ "$has_bitcode" = 1 ]; then
  if [ -s "$out/subst-raw.txt" ]; then
    awk -F'\t' 'FNR == NR { s[$1] = $2; next } ($0 in s) { print s[$0]; next } { print }' \
      "$out/subst-raw.txt" "$build/stage1/objects.txt" > "$out/raw-objects.txt"
  else
    cp "$build/stage1/objects.txt" "$out/raw-objects.txt"
  fi
  { grep -vE '(ipc/server\.o|/dev-host/[^/]+\.o)$' "$out/extra-raw.txt" || true
    grep -E "($build/CMakeFiles/(halo3_game|halo3_sdk)\\.dir/|$probe/obj(-O0)?/)" "$out/raw-objects.txt" || true
  } > "$out/ms-objects.txt"
  { grep -vE "($build/CMakeFiles/(halo3_game|halo3_sdk)\\.dir/|$probe/obj(-O0)?/)" "$out/raw-objects.txt" || true
    grep -E '(ipc/server\.o|/dev-host/[^/]+\.o)$' "$out/extra-raw.txt" || true
  } > "$out/host-objects.txt"
  "$repo/port/build/lto-ms-elf.sh" \
    --ms-list "$out/ms-objects.txt" \
    --host-list "$out/host-objects.txt" \
    --out-dir "$out/lto-ms" \
    --out-list "$out/ms-elf.txt" \
    --cache-dir "$build/stage1/lto-cache-ms" \
    --opt "$opt_level" \
    --jobs "$jobs" \
    --ms-map "$ms_map" \
    --deny-list "$repo/port/sdk/runtime/host-deny-linux.txt" \
    --keep-exports 0
  cat "$out/ms-elf.txt" "$out/host-objects.txt" > "$out/objects-elf.txt"
  objects=$out/objects-elf.txt
  mkdir -p "$build/stage1/lto-cache-host"
  lto_link_flags=(-Wl,--thinlto-jobs="$jobs",--thinlto-cache-dir="$build/stage1/lto-cache-host",--lto-O"$opt_level",--undefined=port_stub_called)
  { cat "$out/ms-elf.txt"
    grep -E '(ipc/server\.o|/dev-host/[^/]+\.o)$' "$out/host-objects.txt" || true
  } > "$out/elf-check.txt"
  xargs -a "$out/elf-check.txt" llvm-objdump -r > "$out/relocs.txt"
  xargs -a "$objects" llvm-nm --defined-only --extern-only --format=just-symbols 2>/dev/null | sort -u > "$out/defined.txt"
  {
    awk 'FNR == NR { if ($0 !~ /^#/ && NF) deny[$1] = 1; next } NF >= 3 && ($3 in deny) { print $3 }' \
      "$repo/port/sdk/runtime/host-deny-linux.txt" "$out/relocs.txt"
    grep -vE '(ipc/server\.o|/dev-host/[^/]+\.o)$' "$out/host-objects.txt" \
      | xargs llvm-nm --undefined-only --format=just-symbols 2>/dev/null \
      | awk 'FNR == NR { if ($0 !~ /^#/ && NF) deny[$1] = 1; next } ($1 in deny) { print $1 }' \
          "$repo/port/sdk/runtime/host-deny-linux.txt" -
  } | sort -u | comm -23 - "$out/defined.txt" > "$out/denied.txt"
else
  { cat "$out/extra.txt"
    if [ -s "$out/subst.txt" ]; then
      awk -F'\t' 'FNR == NR { s[$1] = $2; next } ($0 in s) { print s[$0]; next } { print }' \
        "$out/subst.txt" "$build/stage1/objects-elf.txt"
    else
      cat "$build/stage1/objects-elf.txt"
    fi; } > "$out/objects-elf.txt"
  objects=$out/objects-elf.txt
  xargs -a "$objects" llvm-objdump -r > "$out/relocs.txt"
  xargs -a "$objects" llvm-nm --defined-only --extern-only --format=just-symbols 2>/dev/null | sort -u > "$out/defined.txt"
  awk 'FNR == NR { if ($0 !~ /^#/ && NF) deny[$1] = 1; next } NF >= 3 && ($3 in deny) { print $3 }' \
    "$repo/port/sdk/runtime/host-deny-linux.txt" "$out/relocs.txt" | sort -u | comm -23 - "$out/defined.txt" > "$out/denied.txt"
fi
if [ -s "$out/denied.txt" ]; then
  echo "probe64: denied host symbol(s) referenced without port definition:" >&2
  cat "$out/denied.txt" >&2
  exit 1
fi

# Provide the empty poison-table metadata required by port/sdk/runtime/stub_report.c and h3check.
cat > "$out/no_stubs.c" <<'EOF'
#include "runtime/port_runtime.h"
const port_poisoned_datum port_poison_table[1] = { { 0, 0, 0 } };
const __SIZE_TYPE__ port_poison_count = 0;
EOF
clang --target=x86_64-linux-gnu -c "$out/no_stubs.c" -I"$repo/port/sdk" -o "$out/stubs.o"
printf 'kind\tname\n' > "$out/stubs.tsv"

# Direct 0-filler, 0-stub final link.
clang++ --target=x86_64-linux-gnu -fuse-ld=lld -no-pie -o "$probe/odst_probe" @"$objects" "$out/stubs.o" \
  "${stdcxx[@]}" -lpthread -lm -ldl \
  -Wl,--allow-multiple-definition,--no-dependent-libraries,--wrap=main,--build-id="${PROBE64_BUILD_ID:-sha1}" \
  "${lto_link_flags[@]}" -Wl,--version-script="$out/hide.ver" -Wl,-Map="$out/odst.map" > "$out/link.log" 2>&1 \
  || { tail -40 "$out/link.log"; exit 1; }
echo "probe64: $probe/odst_probe (0 fillers, 0 stubs)"
