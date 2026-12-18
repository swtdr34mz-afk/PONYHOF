#!/bin/sh
# render every switch and key sprite into res/parts/ (tools/partsprites.c; needs python3 + Pillow)
set -e
cd "$(dirname "$0")/.."
gcc -O3 -march=native -ffast-math tools/partsprites.c -o /tmp/pps -lm
mkdir -p res/parts /tmp/pps.d
j() { /tmp/pps "$@" & }
for c in orange:f36a2c turq:7fd0cf green:7cc13a white:eeeeea black:111112; do
  nm=${c%%:*}; hx=${c#*:}
  for p in 0 1; do j rocker 50 26 2 $p 0 $hx /tmp/pps.d/rk_h2_${nm}_$p.raw; done
done
wait
for p in 0 1 2; do j rocker 66 26 3 $p 0 7cc13a /tmp/pps.d/rk_h3_green_$p.raw; j rocker 26 60 3 $p 1 eeeeea /tmp/pps.d/rk_v3_white_$p.raw; done
for p in 0 1; do j rocker 26 46 2 $p 1 7fd0cf /tmp/pps.d/rk_v2_turq_$p.raw; j rocker 26 46 2 $p 1 f36a2c /tmp/pps.d/rk_v2_orange_$p.raw; j rocker 40 18 2 $p 0 111112 /tmp/pps.d/rk_s2_black_$p.raw; done
j rocker 18 30 2 0 1 111112 /tmp/pps.d/rk_pw_black_0.raw
wait
j jack 28 /tmp/pps.d/jack.raw
for d in 0 1; do j key 40 40 $d /tmp/pps.d/key_y_$d.raw; done
wait
for v in 0 1 2 3 4 5; do for d in 0 1; do j pad 30.5 30.5 $d /tmp/pps.d/pad_${d}_$v.raw $v; j pad 40 15 $d /tmp/pps.d/rkey_${d}_$v.raw $v; done; wait; done
wait
python3 - <<'P'
import glob, os
from PIL import Image
for f in glob.glob('/tmp/pps.d/*.raw'):
    b = open(f, 'rb').read(); hdr, rest = b.split(b'\n', 1); w, h = map(int, hdr.split())
    Image.frombytes('RGBA', (w, h), rest).save('res/parts/' + os.path.basename(f)[:-4] + '.png')
P
