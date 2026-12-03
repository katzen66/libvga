#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat >&2 <<'EOF'
Usage: img_to_c_array.sh INPUT [options]

Convert an image to a monochrome bitmap C array declaration.

Options:
  -w, --width N        Resize width in pixels (default: source width)
  -h, --height N       Resize height in pixels (default: source height)
  -t, --threshold N    Threshold 0-255; pixels >= N become 1/F (default: 128)
  -n, --name NAME      C array name (default: image_bitmap)
  -i, --invert         Invert monochrome output
      --msb-first      Pack first pixel into highest nibble of uint32_t (default)
      --lsb-first      Pack first pixel into lowest nibble of uint32_t
      --help           Show this help

Output format:
  - Monochrome bitmap: on = 0xF, off = 0x0 (4 bits per pixel)
  - Packed into uint32_t, 8 pixels per word
  - Row-major order; each row is padded to a whole uint32_t
  - Emits width/height macros and a const uint32_t array
EOF
  exit "${1:-1}"
}

INPUT=""
WIDTH=""
HEIGHT=""
THRESHOLD="128"
NAME="image_bitmap"
INVERT="0"
ORDER="msb"

while [[ $# -gt 0 ]]; do
  case "$1" in
    -w|--width) WIDTH="${2:?Missing value for $1}"; shift 2 ;;
    -h|--height) HEIGHT="${2:?Missing value for $1}"; shift 2 ;;
    -t|--threshold) THRESHOLD="${2:?Missing value for $1}"; shift 2 ;;
    -n|--name) NAME="${2:?Missing value for $1}"; shift 2 ;;
    -i|--invert) INVERT="1"; shift ;;
    --msb-first) ORDER="msb"; shift ;;
    --lsb-first) ORDER="lsb"; shift ;;
    --help) usage 0 ;;
    -*) echo "Unknown option: $1" >&2; usage 1 ;;
    *)
      if [[ -z "$INPUT" ]]; then
        INPUT="$1"; shift
      else
        echo "Unexpected argument: $1" >&2; usage 1
      fi
      ;;
  esac
done

[[ -n "$INPUT" ]] || { echo "Missing INPUT image" >&2; usage 1; }
[[ -f "$INPUT" ]] || { echo "Input file not found: $INPUT" >&2; exit 1; }

for v in "$THRESHOLD"; do
  [[ "$v" =~ ^[0-9]+$ ]] || { echo "Threshold must be an integer 0-255" >&2; exit 1; }
  (( v >= 0 && v <= 255 )) || { echo "Threshold must be 0-255" >&2; exit 1; }
done
for v in ${WIDTH:+"$WIDTH"} ${HEIGHT:+"$HEIGHT"}; do
  [[ "$v" =~ ^[0-9]+$ ]] && (( v > 0 )) || { echo "Width/height must be positive integers" >&2; exit 1; }
done
[[ "$NAME" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]] || { echo "Invalid C identifier for --name: $NAME" >&2; exit 1; }

# Find ImageMagick command.
if command -v magick >/dev/null 2>&1; then
  IM=(magick)
elif command -v convert >/dev/null 2>&1; then
  IM=(convert)
else
  echo "ImageMagick (magick/convert) is required but not found" >&2
  exit 1
fi
command -v python3 >/dev/null 2>&1 || { echo "python3 is required but not found" >&2; exit 1; }

# Determine dimensions.
if [[ -z "$WIDTH" || -z "$HEIGHT" ]]; then
  if command -v identify >/dev/null 2>&1; then
    IDENT=(identify)
  elif command -v magick >/dev/null 2>&1; then
    IDENT=(magick identify)
  else
    IDENT=("${IM[@]}" identify)
  fi
  dims=$("${IDENT[@]}" -format '%w %h' "$INPUT[0]")
  src_w=${dims%% *}
  src_h=${dims##* }
  : "${WIDTH:=$src_w}"
  : "${HEIGHT:=$src_h}"
fi

# Convert to 8-bit grayscale raw bytes, row-major.
# Resize uses '!' to force exact dimensions; remove '!' if aspect-preserving behavior is desired.
tmp_py="$(mktemp "${TMPDIR:-/tmp}/img_to_c_array.XXXXXX.py")"
trap 'rm -f "$tmp_py"' EXIT
cat > "$tmp_py" <<'PY'
import math, os, sys

width = int(sys.argv[1])
height = int(sys.argv[2])
threshold = int(sys.argv[3])
name = sys.argv[4]
invert = sys.argv[5] == "1"
order = sys.argv[6]
source = sys.argv[7]

data = sys.stdin.buffer.read()
expected = width * height
if len(data) != expected:
    sys.stderr.write(
        f"Expected {expected} grayscale bytes ({width}x{height}), got {len(data)}\n"
    )
    sys.exit(1)

pixels = []
for b in data:
    on = b >= threshold
    if invert:
        on = not on
    pixels.append(0xF if on else 0x0)

words_per_row = math.ceil(width / 8)
words = []
for y in range(height):
    row = pixels[y * width:(y + 1) * width]
    for wi in range(words_per_row):
        word = 0
        for i in range(8):
            x = wi * 8 + i
            nib = row[x] if x < width else 0x0
            if order == "msb":
                shift = (7 - i) * 4
            else:
                shift = i * 4
            word |= (nib & 0xF) << shift
        words.append(word)

base = os.path.basename(source)
print(f"/* Generated from: {base} */")
print(f"/* Size: {width}x{height}, threshold: {threshold}, invert: {invert}, order: {order}-first */")
print(f"/* 4 bits/pixel: 1->0xF, 0->0x0; 8 pixels packed per uint32_t, row padded to uint32_t */")
print("#include <stdint.h>")
print()
print(f"#define {name.upper()}_WIDTH {width}")
print(f"#define {name.upper()}_HEIGHT {height}")
print(f"#define {name.upper()}_WORDS_PER_ROW {words_per_row}")
print()
print(f"static const uint32_t {name}[{name.upper()}_HEIGHT][{name.upper()}_WORDS_PER_ROW] = {{")
for y in range(height):
    row_words = words[y * words_per_row:(y + 1) * words_per_row]
    line = ", ".join(f"0x{w:08X}u" for w in row_words)
    comma = "," if y + 1 < height else ""
    print(f"    {{ {line} }}{comma}")
print("};")
PY

"${IM[@]}" "$INPUT[0]" -resize "${WIDTH}x${HEIGHT}!" -colorspace Gray -depth 8 gray:- | \
  python3 "$tmp_py" "$WIDTH" "$HEIGHT" "$THRESHOLD" "$NAME" "$INVERT" "$ORDER" "$INPUT"
