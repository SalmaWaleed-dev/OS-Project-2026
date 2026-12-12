#!/usr/bin/env bash
# Run after building. Captures are QWidgets rendered by the executable.
set -euo pipefail
exe=${1:?Provide the path to the Nexora executable}
base=$(cd "$(dirname "$0")" && pwd)
out=${2:-"$base/../docs/screenshots"}
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -f "$tmp"/*.png; rmdir "$tmp"' EXIT
export QT_SCALE_FACTOR=1
export QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-offscreen}
img=(convert)
if command -v magick >/dev/null; then img=(magick); fi
for page in home setup network local; do
  case $page in
    home)    box=820x455+7+7 ;;
    setup)   box=816x455+847+7 ;;
    network) box=820x446+7+479 ;;
    local)   box=816x446+847+479 ;;
  esac
  if [[ "$exe" != --existing ]]; then
    "$exe" --ui-preview "$page" --capture "$out/$page.png"
  fi
  "${img[@]}" "$base/UI_REFERENCE.webp" -crop "$box" +repage -resize '820x461!' "$tmp/ref.png"
  "${img[@]}" "$out/$page.png" -resize '820x461!' "$tmp/app.png"
  "${img[@]}" "$tmp/ref.png" "$tmp/app.png" -background '#060720' +append -gravity center -splice 10x0 -bordercolor '#060720' -border 1x5 "$tmp/$page.png"
done
"${img[@]}" "$tmp"/{home,setup,network,local}.png -append "$out/comparison.png"
