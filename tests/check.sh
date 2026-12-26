#!/bin/bash
set -euo pipefail
export LC_ALL=C
app=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
root=$(realpath "$(dirname "$0")/..")
cd "$tmp"
"$app" --license > license.txt
{ cat "$root/LICENSE"; echo; cat "$root/NOTICE"; echo; } > expected.txt
cmp license.txt expected.txt
export XDG_CONFIG_HOME="$tmp"
"$app" --help > help.default
grep -q "Convert images to ASCII" help.default
"$app" --lang en --help > help.en
grep -q "Convert images to ASCII" help.en
"$app" --lang ru --help > help.ru
grep -q "Конвертер изображений" help.ru
"$app" --size 1377x791 --png custom.png
[[ $(od -An -tx1 -j16 -N8 custom.png | tr -d ' \n') == 0000056100000317 ]]
"$app" --png demo.png --txt demo.txt
[[ $(od -An -tx1 -j16 -N8 demo.png | tr -d ' \n') == 00000a0000000438 ]]
awk 'length!=426 || /[^ -~]/{exit 1} END{if(NR!=90) exit 1}' demo.txt
"$app" --invert --png inverted.png --txt inverted.txt
if cmp -s inverted.txt demo.txt || cmp -s inverted.png demo.png; then exit 1; fi
"$app" demo.png --cell 4 --fit --color source --txt fine.txt --png fine.png
awk 'length!=640 || /[^ -~]/{exit 1} END{if(NR!=135) exit 1}' fine.txt
"$app" demo.png --cell 4 --fit --color ice --txt ice.txt --png ice.png
cmp fine.txt ice.txt
if cmp -s fine.png ice.png; then exit 1; fi
"$app" demo.png --size 3440x1440 --cell 10 --color paper --txt wide.txt
awk 'length!=344 {exit 1} END{if(NR!=72) exit 1}' wide.txt
reject() { if "$app" "$@" 2>/dev/null; then echo "Unexpected success: $*"; exit 1; fi; }
"$app" --color gradient --png gradient.png
cmp demo.png gradient.png
for color in mono '#ff3388' source '#0044cc,#ff9933' '#123456,#ff4400,#abcdef,#340056,#123404,#ff2345'; do
  "$app" --color "$color" --png color.png --txt color.txt
  cmp demo.txt color.txt
  if cmp -s demo.png color.png; then exit 1; fi
done
reject --color '#abcdef,' --png fail.png
reject --color '#45678x' --png fail.png
reject --color '#111111,#222222,#333333,#444444,#555555,#666666,#777777' --png fail.png
reject demo.png --png ./demo.png
reject --png bad --txt ./bad
reject missing.jpg --txt test.txt
reject --cell 0 --txt test.txt
reject --size 9999x9999 --png test.png
for option in --regular '--typeface Pixel'; do
  "$app" $option --png variant.png
  if cmp -s variant.png demo.png; then exit 1; fi
done
"$app" --typeface "$root/data/DejaVuSansMono.ttf" --txt custom-font.txt
grep -q '[!-~]' custom-font.txt
"$app" --braille --txt dots.txt --png dots.png
"$app" --braille --regular --txt thin.txt --png thin.png
cmp dots.txt thin.txt
if cmp -s dots.png thin.png; then exit 1; fi
awk 'length!=1278{exit 1} END{if(NR!=90) exit 1}' dots.txt
reject --typeface missing-font.ttf --txt test.txt
reject --typeface demo.png --txt test.txt
reject --typeface Pixel --braille --txt test.txt
echo 'ASCIIGun OK'
