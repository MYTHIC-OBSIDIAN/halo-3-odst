#!/usr/bin/env bash
# Rasterize ODST's SVG menu logos and Superintendent expressions for odst_hd_logo.cpp.
set -euo pipefail
out=$1
extra=$(cd "$(dirname "$0")/extra" && pwd)
mkdir -p "$out"

render_svg() {
  local src=$1 dst=$2 w=$3 h=$4
  if command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w "$w" -h "$h" "$src" -o "$dst"
  elif command -v inkscape >/dev/null 2>&1; then
    inkscape "$src" --export-type=png --export-width="$w" --export-height="$h" --export-background-opacity=0 --export-filename="$dst"
  else
    echo "render-menu-logos: need rsvg-convert or inkscape" >&2
    exit 1
  fi
}

render_svg "$extra/halo-3-odst.svg" "$out/odst_hd_logo.png" 2048 512

bungie_svg=$out/bungie_hd_logo_framed.svg
sed -e 's/width="1000" height="291\.3"/width="992" height="384" style="color:#ffffff" preserveAspectRatio="none"/' \
    -e 's/viewBox="0 0 1000 291\.3"/viewBox="-0.4923 -7.5488 971.8799 377.5848"/' \
    "$extra/bungie-logo.svg" > "$bungie_svg"
render_svg "$bungie_svg" "$out/bungie_hd_logo.png" 992 384

for expr in neutral happy skeptical blinking; do
  render_svg "$extra/superintendent-$expr.svg" "$out/superintendent_$expr.png" 540 540
done
