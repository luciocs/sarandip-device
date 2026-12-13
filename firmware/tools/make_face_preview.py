#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Turns the host renderer output (frames.rgb + frames.txt) into the preview MP4 and a contact sheet.
# usage: make_preview.py FRAMES_DIR OUT_DIR
import sys, os, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFont
src, out = sys.argv[1], sys.argv[2]
W = H = 240
raw = np.fromfile(os.path.join(src, 'frames.rgb'), dtype=np.uint8).reshape(-1, H, W, 3)
lab = [l.split() for l in open(os.path.join(src, 'frames.txt'))]
lab = [[('idle' if l[0] == 'end' else l[0])] + l[1:] for l in lab]
n = len(raw); S = 2; D = W * S
mask = Image.new('L', (D * 4, D * 4), 0); ImageDraw.Draw(mask).ellipse([0, 0, D * 4 - 1, D * 4 - 1], fill=255); mask = mask.resize((D, D), Image.LANCZOS)
fp = '/usr/share/fonts/truetype/dejavu/DejaVuSans'
f = ImageFont.truetype(fp + '-Bold.ttf', 22); fs = ImageFont.truetype(fp + '.ttf', 15)
names = {'boot': 'boot', 'idle': 'idle / ambient listening', 'listening': 'listening', 'thinking': 'thinking', 'speaking': 'speaking', 'muted': 'muted', 'error': 'error'}
def compose(i, caption=True):
    im = Image.fromarray(raw[i]).resize((D, D), Image.BICUBIC)
    cv = Image.new('RGB', (D + 80, D + 120), (38, 38, 42)); d = ImageDraw.Draw(cv)
    d.ellipse([34, 34, D + 46, D + 46], fill=(10, 10, 10)); cv.paste(im, (40, 40), mask)
    st = lab[i][0]; fa = float(lab[i][1]); la = float(lab[i][2]); txt = names[st]
    if st == 'idle': txt += '  -  logo' if la > 0.5 else ('  -  rosto' if fa > 0.5 else '  -  transicao')
    if caption:
        d.text((40, D + 62), txt, fill=(235, 235, 235), font=f)
        d.text((40, D + 94), 'simulacao em PC do mesmo codigo do firmware, 20 fps', fill=(150, 150, 155), font=fs)
    return cv
p = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % (D + 80, D + 120), '-r', '20', '-i', '-',
                      '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '24', '-preset', 'medium', os.path.join(out, 'face_preview.mp4')], stdin=subprocess.PIPE)
for i in range(n): p.stdin.write(compose(i).tobytes())
p.stdin.close(); p.wait()
# contact sheet: first frame of the interesting moments
def find(pred, start=0):
    for i in range(start, n):
        if pred(lab[i]): return i
    return None
picks = []
fi = find(lambda l: l[0] == 'idle' and float(l[1]) > 0.97); picks.append(('idle: rosto', fi))
li = find(lambda l: l[0] == 'idle' and float(l[2]) > 0.97); picks.append(('idle: logo', li))
ti = find(lambda l: l[0] == 'idle' and 0.25 < float(l[2]) < 0.75, li or 0); picks.append(('logo -> rosto (meio)', ti))
for st, off, nm in (('listening', 30, 'listening'), ('thinking', 44, 'thinking'), ('speaking', 80, 'speaking'), ('speaking', 40, 'volume (touch slider)'), ('muted', 30, 'muted'), ('error', 12, 'error')):
    i = find(lambda l, st=st: l[0] == st); picks.append((nm, None if i is None else i + off))
cols = 3; cell = 240; m = 16; rows = (len(picks) + cols - 1) // cols
sheet = Image.new('RGB', (cols * (cell + m) + m, rows * (cell + m + 22) + m), (38, 38, 42)); d = ImageDraw.Draw(sheet)
m2 = Image.new('L', (cell * 4, cell * 4), 0); ImageDraw.Draw(m2).ellipse([0, 0, cell * 4 - 1, cell * 4 - 1], fill=255); m2 = m2.resize((cell, cell), Image.LANCZOS)
for k, (nm, i) in enumerate(picks):
    if i is None: continue
    x = m + (k % cols) * (cell + m); y = m + (k // cols) * (cell + m + 22)
    sheet.paste(Image.fromarray(raw[min(i, n - 1)]), (x, y), m2); d.text((x, y + cell + 4), nm, fill=(235, 235, 235), font=fs)
sheet.save(os.path.join(out, 'face_faces.png'))
print(n, 'frames', os.path.getsize(os.path.join(out, 'face_preview.mp4')), 'bytes', picks)
