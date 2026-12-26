# Renders the piece for strings with the devices of this checkout: sh playground/strings/run.sh, from the root. Leaves tmp/strings/piece.wav.
set -e
root=$(pwd); mkdir -p tmp/strings/w; cd tmp/strings; cp "$root"/playground/strings/*.mjs .
for d in string-section solo-violin solo-viola solo-cello double-bass; do cp "$root/cpp/devices/$d/device.json" "w/$d.json"; cp "$root/src/dsp/wasm/$d.wasm" w/; done
cp "$root/playground/strings/hall.json" w/fdn-reverb.json; cp "$root/src/dsp/wasm/fdn-reverb.wasm" w/
for v in v1 v2 va vc cb sv sa sc sb; do node one.mjs $v stems; done
node mix.mjs stems piece.wav; node check.mjs | head -9
