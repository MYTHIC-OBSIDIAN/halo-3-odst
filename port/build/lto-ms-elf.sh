#!/usr/bin/env bash
# port/build/lto-ms-elf.sh: run ThinLTO across MS-ABI (x86_64-pc-windows-msvc-elf) LLVM bitcode objects,
# producing native ELF64 objects renamed via elf-names.sh (`@` -> `!` and optional ms_libc_linux64.map).
#
# Separate from the final ld.lld link because:
#   1) ld.lld parses `@@` in MS-mangled names as ELF symbol versions even on bitcode, collapsing overloads.
#      llvm-lto2 operates on bitcode symtabs verbatim without symbol-version parsing.
#   2) MS-ABI objects (wchar_size=2) and Linux host objects (wchar_size=4) cannot share one LTO context.
#   3) llvm-lto2 emits ELF64 objects so elf-names.sh can rename `@` -> `!` and redirect libc/libm calls
#      (including any memcpy/memset/libm calls lowered during LTO codegen) to __ms_* wrappers.
set -euo pipefail

ms_list=""
host_list=""
out_dir=""
out_list=""
cache_dir=""
opt_level="2"
jobs="8"
ms_map=""
deny_list=""
keep_exports="0"
emulated_tls="0"

while [ $# -gt 0 ]; do
  case $1 in
    --ms-list) ms_list=$2; shift 2 ;;
    --host-list) host_list=$2; shift 2 ;;
    --out-dir) out_dir=$2; shift 2 ;;
    --out-list) out_list=$2; shift 2 ;;
    --cache-dir) cache_dir=$2; shift 2 ;;
    --opt) opt_level=$2; shift 2 ;;
    --jobs) jobs=$2; shift 2 ;;
    --ms-map) ms_map=$2; shift 2 ;;
    --deny-list) deny_list=$2; shift 2 ;;
    --keep-exports) keep_exports=$2; shift 2 ;;
    --emulated-tls) emulated_tls=$2; shift 2 ;;
    *) echo "lto-ms-elf.sh: unknown arg $1" >&2; exit 2 ;;
  esac
done

[ -n "$ms_list" ] && [ -n "$out_dir" ] && [ -n "$out_list" ] || {
  echo "lto-ms-elf.sh: --ms-list, --out-dir, and --out-list are required" >&2
  exit 2
}

here=$(cd "$(dirname "$0")" && pwd)
llvm_lto2=$(command -v llvm-lto2 || command -v llvm-lto2-22 || true)
if [ -z "$llvm_lto2" ]; then
  llvm_lto2=$(compgen -c llvm-lto2- 2>/dev/null | sort -V | tail -n 1 || true)
fi
[ -n "$llvm_lto2" ] || { echo "lto-ms-elf.sh: llvm-lto2 not found" >&2; exit 1; }
raw_dir="$out_dir/raw"
elf_dir="$out_dir/elf"
mkdir -p "$raw_dir" "$elf_dir"
[ -z "$cache_dir" ] || mkdir -p "$cache_dir"

# Split MS-ABI inputs into LLVM bitcode vs any native ELF objects.
bc_list="$out_dir/bc.txt"
nat_list="$out_dir/nat.txt"
: > "$bc_list"
: > "$nat_list"
if [ -s "$ms_list" ]; then
  file -f "$ms_list" | awk -v bc="$bc_list" -v nat="$nat_list" '
    {
      idx = index($0, ": ")
      path = substr($0, 1, idx - 1)
      desc = substr($0, idx + 2)
      if (desc ~ /LLVM (IR )?bitcode/) print path > bc
      else print path > nat
    }
  '
fi

: > "$out_list"
if [ -s "$nat_list" ]; then
  while IFS= read -r obj; do
    rel=$(printf '%s\n' "$obj" | sed 's|^/||; s|/|_|g')
    "$here/elf-names.sh" "$obj" "$elf_dir/nat_$rel" "$ms_map"
    printf '%s\n' "$elf_dir/nat_$rel" >> "$out_list"
  done < "$nat_list"
fi

if [ ! -s "$bc_list" ]; then
  exit 0
fi

# Collect symbols that must stay visible outside the MS-ABI LTO unit:
#   - symbols referenced by host objects (runtime/data/gpu) and any native objects
#   - main (referenced as __real_main via --wrap=main from entry_linux.c)
#   - port_poison_table / port_poison_count
#   - host-deny-linux.txt symbols (so defined.txt proves winsock_offline defines them)
ext_file="$out_dir/ext_refs.txt"
{
  printf 'main\nport_poison_table\nport_poison_count\n'
  if [ -n "$host_list" ] && [ -s "$host_list" ]; then
    xargs -a "$host_list" llvm-nm --undefined-only --format=just-symbols 2>/dev/null || true
  fi
  if [ -s "$nat_list" ]; then
    xargs -a "$nat_list" llvm-nm --undefined-only --format=just-symbols 2>/dev/null || true
  fi
  if [ -n "$deny_list" ] && [ -f "$deny_list" ]; then
    awk '$0 !~ /^#/ && NF { print $1 }' "$deny_list"
  fi
} | sort -u > "$ext_file"

# Dump bitcode symbol tables in exact file order.
symtab="$out_dir/symtab.txt"
xargs -a "$bc_list" -s 1048576 "$llvm_lto2" dump-symtab > "$symtab"

# Build llvm-lto2 resolution response file.
rsp="$out_dir/lto.rsp"
awk -v opt="$opt_level" -v jobs="$jobs" -v cache="$cache_dir" -v out_obj="$raw_dir/ms_lto.o" -v keep="$keep_exports" -v emutls="$emulated_tls" '
  FILENAME == ARGV[1] { ext[$0] = 1; next }
  FILENAME == ARGV[2] { files[++nfiles] = $0; next }
  /^version:/ { cur++; next }
  /^[A-Z-]{8} / {
    flags = substr($0, 1, 8)
    sym = substr($0, 10)
    is_undef = (substr(flags, 2, 1) == "U")
    is_weak  = (substr(flags, 4, 1) == "W")
    rec_cnt++
    rec_file[rec_cnt] = cur
    rec_sym[rec_cnt] = sym
    rec_undef[rec_cnt] = is_undef
    if (!is_undef) {
      if (!(sym in def_file) || (def_weak[sym] && !is_weak)) {
        def_file[sym] = cur
        def_weak[sym] = is_weak
      }
    }
    next
  }
  END {
    if (cur != nfiles) {
      printf "lto-ms-elf.sh: symtab count mismatch (%d vs %d)\n", cur, nfiles > "/dev/stderr"
      exit 1
    }
    printf "-O%s\n", opt
    if (emutls == "1") {
      printf "-relocation-model=pic\n"
      printf "--emulated-tls\n"
    } else {
      printf "-relocation-model=static\n"
    }
    printf "-thinlto-threads=%s\n", jobs
    if (cache != "") printf "-cache-dir=%s\n", cache
    printf "-o\n%s\n", out_obj
    for (i = 1; i <= rec_cnt; i++) {
      f = files[rec_file[i]]
      s = rec_sym[i]
      if (rec_undef[i]) {
        res = ""
      } else if (def_file[s] == rec_file[i]) {
        if (s == "main") {
          res = "px"
        } else if ((s in ext) || (keep == "1" && (substr(s, 1, 1) != "?" || index(s, "@@3") > 0))) {
          res = "plx"
        } else {
          res = "pl"
        }
      } else {
        res = ""
      }
      printf "-r\n\"%s,%s,%s\"\n", f, s, res
    }
    for (i = 1; i <= nfiles; i++) {
      printf "\"%s\"\n", files[i]
    }
  }
' "$ext_file" "$bc_list" "$symtab" > "$rsp"

rm -f "$raw_dir"/ms_lto.o.* "$elf_dir"/ms_lto.o.*
"$llvm_lto2" run @"$rsp"

find "$raw_dir" -maxdepth 1 -name 'ms_lto.o.*' -type f | sort -V > "$out_dir/raw_objs.txt"
sed "s|^$raw_dir/||" "$out_dir/raw_objs.txt" \
  | xargs -P"$jobs" -I{} "$here/elf-names.sh" "$raw_dir/{}" "$elf_dir/{}" "$ms_map"
sed "s|^$raw_dir/|$elf_dir/|" "$out_dir/raw_objs.txt" >> "$out_list"
