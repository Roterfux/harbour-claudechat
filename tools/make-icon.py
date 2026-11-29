#!/usr/bin/env python3
# Draws the app icon and writes icons/<size>/harbour-claudechat.png for all
# Sailfish sizes: warm round background, a white chat bubble with three dots
# (chats) in front of a second bubble with "</>" (Claude Code sessions).
# Usage: python3 tools/make-icon.py   (needs Pillow)
import os

from PIL import Image, ImageDraw, ImageFilter

S = 1024                      # drawing size, scaled down per icon size
SIZES = (86, 108, 128, 172)
TOP = (236, 140, 98)          # warm clay, light
BOTTOM = (168, 70, 46)        # warm clay, dark
BACK = (255, 236, 222)        # back bubble, cream
INK = (176, 78, 50)           # dots and code sign

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

# Round background, diagonal gradient.
grad = Image.new("RGBA", (S, S))
gp = grad.load()
for y in range(S):
    for x in range(0, S, 4):
        t = min(1.0, max(0.0, (x * 0.35 + y) / (S * 1.35)))
        c = tuple(int(a + (b - a) * t) for a, b in zip(TOP, BOTTOM)) + (255,)
        for k in range(4):
            gp[x + k, y] = c
mask = Image.new("L", (S, S), 0)
m = S * 0.02
ImageDraw.Draw(mask).ellipse([m, m, S - m, S - m], fill=255)
img.paste(grad, (0, 0), mask)


def bubble(layer, box, tail, color, radius):
    d = ImageDraw.Draw(layer)
    d.rounded_rectangle(box, radius=radius, fill=color)
    d.polygon(tail, fill=color)


def shadow_of(layer, offset, blur, alpha):
    a = layer.split()[3].point(lambda v: v * alpha // 255)
    sh = Image.new("RGBA", layer.size, (60, 20, 10, 0))
    sh.putalpha(a)
    sh = sh.filter(ImageFilter.GaussianBlur(blur))
    out = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    out.paste(sh, offset, sh)
    return out


# Back bubble (top right, tail to the right) with "</>".
back = Image.new("RGBA", (S, S), (0, 0, 0, 0))
bx0, by0, bx1, by1 = S * 0.40, S * 0.15, S * 0.83, S * 0.50
bubble(back, [bx0, by0, bx1, by1],
       [(S * 0.70, by1 - S * 0.03), (S * 0.78, S * 0.62), (S * 0.62, by1 - S * 0.01)], BACK, S * 0.09)
d = ImageDraw.Draw(back)
w = int(S * 0.034)
cy, h = S * 0.295, S * 0.07
d.line([(S * 0.555, cy - h), (S * 0.505, cy), (S * 0.555, cy + h)], fill=INK, width=w, joint="curve")
d.line([(S * 0.675, cy - h), (S * 0.725, cy), (S * 0.675, cy + h)], fill=INK, width=w, joint="curve")
d.line([(S * 0.640, cy - h * 1.15), (S * 0.590, cy + h * 1.15)], fill=INK, width=w)
for (x, y) in [(S * 0.555, cy - h), (S * 0.555, cy + h), (S * 0.675, cy - h), (S * 0.675, cy + h),
               (S * 0.640, cy - h * 1.15), (S * 0.590, cy + h * 1.15)]:
    d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=INK)   # round line ends

# Front bubble (bottom left, tail to the left) with three dots.
front = Image.new("RGBA", (S, S), (0, 0, 0, 0))
fx0, fy0, fx1, fy1 = S * 0.15, S * 0.42, S * 0.67, S * 0.79
bubble(front, [fx0, fy0, fx1, fy1],
       [(S * 0.27, fy1 - S * 0.04), (S * 0.21, S * 0.89), (S * 0.40, fy1 - S * 0.01)], (255, 255, 255), S * 0.10)
d = ImageDraw.Draw(front)
r = S * 0.042
for i in range(3):
    cx = S * (0.29 + i * 0.12)
    d.ellipse([cx - r, S * 0.605 - r, cx + r, S * 0.605 + r], fill=INK)

for layer in (back, front):
    img = Image.alpha_composite(img, shadow_of(layer, (0, int(S * 0.012)), S * 0.012, 90))
    img = Image.alpha_composite(img, layer)
# Keep everything inside the circle.
clip = Image.new("RGBA", (S, S), (0, 0, 0, 0))
clip.paste(img, (0, 0), mask)
img = clip

for size in SIZES:
    out = os.path.join(root, "icons", "%dx%d" % (size, size), "harbour-claudechat.png")
    img.resize((size, size), Image.LANCZOS).save(out, optimize=True)
    print(out)
if os.environ.get("ICON_PREVIEW"):   # optional big preview for checking
    img.resize((512, 512), Image.LANCZOS).save(os.environ["ICON_PREVIEW"])
