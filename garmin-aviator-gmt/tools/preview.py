#!/usr/bin/env python3
"""Preview renderer for the Aviator GMT watch face.

Mirrors the geometry of the Monkey C sources (same constants, same
relative layout) so the design can be checked without the Connect IQ SDK.
System fonts of the watch are approximated with DejaVu Sans.

    python3 tools/preview.py [size] [outdir]
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

BG, FG, DIM, OUTLINE, AOD, ACCENT = "#05080C", "#E6E6E6", "#4A5058", "#0B0F14", "#9C9C9C", "#C0392B"
TWO_PI = 2 * math.pi
SS = 4  # supersampling factor (anti-aliasing)


class Canvas:
    def __init__(self, size):
        self.size = size
        self.img = Image.new("RGB", (size * SS, size * SS), BG)
        self.d = ImageDraw.Draw(self.img)
        self.pen = 1
        self.color = FG

    # --- primitives (input in device pixels) ---------------------------
    def line(self, x1, y1, x2, y2):
        w = max(1, int(self.pen * SS))
        self.d.line([(x1 * SS, y1 * SS), (x2 * SS, y2 * SS)], fill=self.color, width=w)
        if self.pen >= 2:  # soften joints like the device does
            r = w / 2
            for x, y in ((x1, y1), (x2, y2)):
                self.d.ellipse([x * SS - r, y * SS - r, x * SS + r, y * SS + r], fill=self.color)

    def circle(self, x, y, r):
        self.d.ellipse([(x - r) * SS, (y - r) * SS, (x + r) * SS, (y + r) * SS],
                       outline=self.color, width=max(1, int(self.pen * SS)))

    def ellipse(self, x, y, a, b):
        self.d.ellipse([(x - a) * SS, (y - b) * SS, (x + a) * SS, (y + b) * SS],
                       outline=self.color, width=max(1, int(self.pen * SS)))

    def fill_circle(self, x, y, r):
        self.d.ellipse([(x - r) * SS, (y - r) * SS, (x + r) * SS, (y + r) * SS], fill=self.color)

    def fill_rect(self, x, y, w, h):
        self.d.rectangle([x * SS, y * SS, (x + w) * SS, (y + h) * SS], fill=self.color)

    def fill_poly(self, pts):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=self.color)

    def text(self, x, y, size_px, text, anchor="mm", bold=True):
        path = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else \
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
        try:
            font = ImageFont.truetype(path, int(size_px * SS))
        except OSError:
            font = ImageFont.load_default()
        self.d.text((x * SS, y * SS), text, fill=self.color, font=font, anchor=anchor)

    def result(self):
        return self.img.resize((self.size, self.size), Image.LANCZOS)


# --- Geo -----------------------------------------------------------------
def pen(r, f, m):
    return max(m, round(r * f))


def pt(cx, cy, ang, along, across):
    s, c = math.sin(ang), math.cos(ang)
    return (cx + along * s + across * c, cy - along * c + across * s)


def radial_line(cv, cx, cy, ang, r1, r2):
    a, b = pt(cx, cy, ang, r1, 0), pt(cx, cy, ang, r2, 0)
    cv.line(*a, *b)


def polyline(cv, pts, closed):
    for i in range(len(pts) - 1):
        cv.line(*pts[i], *pts[i + 1])
    if closed and len(pts) > 2:
        cv.line(*pts[-1], *pts[0])


def radial_rect(cv, cx, cy, ang, a1, a2, hw):
    polyline(cv, [pt(cx, cy, ang, a1, -hw), pt(cx, cy, ang, a2, -hw),
                  pt(cx, cy, ang, a2, hw), pt(cx, cy, ang, a1, hw)], True)


# --- StrokeFont ----------------------------------------------------------
GLYPHS = {
    0: [[4, 0, 16, 0, 20, 3, 20, 17, 16, 20, 4, 20, 0, 17, 0, 3, 4, 0]],
    1: [[5, 4, 12, 0, 12, 20]],
    2: [[0, 3, 4, 0, 16, 0, 20, 3, 20, 8, 0, 20, 20, 20]],
    3: [[0, 2, 3, 0, 16, 0, 20, 3, 20, 7, 16, 10, 7, 10], [16, 10, 20, 13, 20, 17, 16, 20, 3, 20, 0, 18]],
    4: [[15, 20, 15, 0, 0, 14, 20, 14]],
    5: [[20, 0, 2, 0, 0, 9, 15, 8, 20, 11, 20, 17, 16, 20, 3, 20, 0, 18]],
    6: [[18, 1, 15, 0, 5, 0, 0, 4, 0, 17, 4, 20, 16, 20, 20, 17, 20, 12, 16, 9, 4, 9, 0, 12]],
    7: [[0, 0, 20, 0, 7, 20]],
    8: [[4, 0, 16, 0, 19, 3, 19, 6, 16, 9, 4, 9, 1, 6, 1, 3, 4, 0],
        [4, 9, 16, 9, 20, 12, 20, 17, 16, 20, 4, 20, 0, 17, 0, 12, 4, 9]],
    9: [[2, 19, 5, 20, 15, 20, 20, 16, 20, 3, 16, 0, 4, 0, 0, 3, 0, 8, 4, 11, 16, 11, 20, 8]],
}


def draw_radial(cv, cx, cy, ang, rc, h, text):
    gw, gap = h * 0.58, h * 0.22
    total = len(text) * gw + (len(text) - 1) * gap
    s, c = math.sin(ang), math.cos(ang)
    ox, oy = cx + rc * s, cy - rc * c
    for i, ch in enumerate(text):
        x0 = -total / 2 + i * (gw + gap)
        for p in GLYPHS[int(ch)]:
            prev = None
            for j in range(0, len(p), 2):
                lx = x0 + p[j] / 20 * gw
                ly = -h / 2 + p[j + 1] / 20 * h
                cur = (ox + lx * c - ly * s, oy + lx * s + ly * c)
                if prev:
                    cv.line(*prev, *cur)
                prev = cur


# --- Dial ----------------------------------------------------------------
def hour_index(cv, cx, cy, r, h, num_pen, mark_pen, with_label):
    ang = h * TWO_PI / 24
    if with_label:
        cv.pen = num_pen
        draw_radial(cv, cx, cy, ang, r * 0.808, r * 0.072, "24" if h == 0 else "%02d" % h)
    cv.pen = mark_pen
    if h == 0:
        polyline(cv, [pt(cx, cy, ang, r * 0.758, -r * 0.074), pt(cx, cy, ang, r * 0.758, r * 0.074),
                      pt(cx, cy, ang, r * 0.600, 0)], True)
        return
    cv.pen = num_pen
    radial_line(cv, cx, cy, ang, r * 0.715, r * 0.766)
    cv.pen = mark_pen
    if h in (6, 18):
        radial_rect(cv, cx, cy, ang, r * 0.665, r * 0.715, r * 0.056)
    elif h == 12:
        radial_rect(cv, cx, cy, ang, r * 0.635, r * 0.715, r * 0.112)
    else:
        cv.circle(*pt(cx, cy, ang, r * (0.715 - 0.040), 0), r * 0.040)


def dial_static(cv, cx, cy, r):
    thin, mid, thick = pen(r, 0.006, 1), pen(r, 0.011, 1), pen(r, 0.016, 2)
    cv.color, cv.pen = DIM, thin
    cv.circle(cx, cy, r * 0.885)
    cv.color = FG
    for i in range(60):
        ang = i * TWO_PI / 60
        if i % 10 == 0:
            cv.pen = mid
            draw_radial(cv, cx, cy, ang, r * 0.938, r * 0.052, "60" if i == 0 else str(i))
        elif i % 5 == 0:
            cv.pen = mid
            radial_rect(cv, cx, cy, ang, r * 0.905, r * 0.980, r * 0.014)
        else:
            cv.pen = thin
            radial_line(cv, cx, cy, ang, r * 0.945, r * 0.980)
    for k in range(48):
        ang = k * TWO_PI / 48
        if k % 4 == 0:
            hour_index(cv, cx, cy, r, k // 2, mid, thick, True)
        elif k % 2 == 0:
            cv.pen = mid
            radial_line(cv, cx, cy, ang, r * 0.778, r * 0.830)
        else:
            cv.pen = thin
            radial_line(cv, cx, cy, ang, r * 0.790, r * 0.818)


def dial_reduced(cv, cx, cy, r):
    cv.color, cv.pen = AOD, 1
    for i in range(12):
        radial_rect(cv, cx, cy, i * TWO_PI / 12, r * 0.905, r * 0.980, r * 0.014)
    for h in range(0, 24, 2):
        hour_index(cv, cx, cy, r, h, 1, 1, False)


# --- Hands ---------------------------------------------------------------
def lance(cv, cx, cy, ang, ln, width, r, outline_only, color):
    w2 = width / 2
    s0, sj, sT = ln * 0.16, ln * 0.52, ln * 0.84
    g2, sl, ws = r * 0.012, w2 * 0.25, w2 * 0.32
    P = lambda a, b: pt(cx, cy, ang, a, b)
    stem = [P(ln * -0.06, -ws), P(s0 + w2 * 0.2, -ws), P(s0 + w2 * 0.2, ws), P(ln * -0.06, ws)]
    seg_a = [P(s0, -w2 * 0.55), P(s0 + w2 * 0.45, -w2), P(sj - g2 - sl, -w2), P(sj - g2 + sl, w2),
             P(s0 + w2 * 0.45, w2), P(s0, w2 * 0.55)]
    seg_b = [P(sj + g2 - sl, -w2), P(sT, -w2), P(ln, 0), P(sT, w2), P(sj + g2 + sl, w2)]
    cv.color = color
    if outline_only:
        cv.pen = pen(r, 0.008, 1)
        polyline(cv, seg_a, True)
        polyline(cv, seg_b, True)
        radial_line(cv, cx, cy, ang, ln * -0.06, s0)
        return
    for poly in (stem, seg_a, seg_b):
        cv.fill_poly(poly)
    cv.color, cv.pen = OUTLINE, pen(r, 0.008, 1)
    polyline(cv, seg_a, True)
    polyline(cv, seg_b, True)


def gmt(cv, cx, cy, ang, r, color, low):
    cv.color, cv.pen = color, (pen(r, 0.008, 1) if low else pen(r, 0.016, 2))
    base, tip, hw = r * 0.630, r * 0.735, r * 0.048
    polyline(cv, [pt(cx, cy, ang, base, -hw), pt(cx, cy, ang, tip, 0), pt(cx, cy, ang, base, hw)], True)
    radial_line(cv, cx, cy, ang, r * 0.585, base)


def seconds(cv, cx, cy, ang, r):
    cv.color, cv.pen = FG, pen(r, 0.008, 1)
    radial_line(cv, cx, cy, ang, -r * 0.16, r * 0.86)
    cv.pen = pen(r, 0.022, 3)
    radial_line(cv, cx, cy, ang, -r * 0.16, -r * 0.07)


def cap(cv, cx, cy, r, color, outline_only):
    cv.color = color
    if outline_only:
        cv.pen = 1
        cv.circle(cx, cy, r * 0.030)
        return
    cv.fill_circle(cx, cy, r * 0.034)
    cv.color = BG
    cv.fill_circle(cx, cy, r * 0.013)


# --- Icons ---------------------------------------------------------------
def rel(cv, x, y, s, co, closed):
    polyline(cv, [(x + co[i] * s, y + co[i + 1] * s) for i in range(0, len(co), 2)], closed)


def cloud(cv, x, y, s, fg, p):
    circ = [(-0.22, 0.08, 0.20), (0.05, -0.06, 0.28), (0.28, 0.10, 0.18)]
    cv.color = fg
    for a, b, rr in circ:
        cv.fill_circle(x + a * s, y + b * s, rr * s)
    cv.fill_rect(x - 0.22 * s, y + 0.08 * s, 0.50 * s, 0.20 * s)
    cv.color = BG
    for a, b, rr in circ:
        cv.fill_circle(x + a * s, y + b * s, rr * s - p)
    cv.fill_rect(x - 0.22 * s, y + 0.08 * s, 0.50 * s, 0.20 * s - p)
    cv.color = fg


def heart(cv, x, y, s):
    k, pts = 0.5 / 17, []
    for i in range(24):
        t = i * TWO_PI / 24
        hx = 16 * math.sin(t) ** 3
        hy = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((x + hx * k * s, y - (hy + 2) * k * s))
    polyline(cv, pts, True)


def field_icon(cv, field, x, y, s, fg, p):
    cv.color, cv.pen = fg, p
    if field == "bb":
        rel(cv, x, y, s, [-0.24, -0.38, 0.24, -0.38, 0.24, 0.48, -0.24, 0.48], True)
        rel(cv, x, y, s, [-0.10, -0.38, -0.10, -0.48, 0.10, -0.48, 0.10, -0.38], False)
        rel(cv, x, y, s, [0.07, -0.25, -0.09, 0.08, 0.09, 0.02, -0.07, 0.35], False)
    elif field == "hr":
        heart(cv, x, y, s)
    elif field == "steps":
        for a, b in ((-0.17, 0.02), (0.17, -0.14)):
            cv.ellipse(x + a * s, y + b * s, 0.12 * s, 0.22 * s)
            cv.ellipse(x + a * s, y + b * s + 0.36 * s, 0.09 * s, 0.08 * s)


# --- complete face -------------------------------------------------------
def render(size, aod=False, hh=10, mm=8, ss=37, gmt_h=15.2,
           left=("bb", "50", 0.5), bottom=("hr", "72", 0.21), temp="1°", date="WED 25"):
    cv = Canvas(size)
    cx = cy = r = size / 2
    if aod:
        dial_reduced(cv, cx, cy, r)
    else:
        dial_static(cv, cx, cy, r)
    fg = AOD if aod else FG
    p = 1 if aod else pen(r, 0.011, 1)

    # weather
    cv.pen = p
    cloud(cv, cx, cy - r * 0.43, r * 0.15, fg, p)
    cv.text(cx, cy - r * 0.27, r * 0.13, temp)

    # sub-dials
    for (fld, txt, frac), (gx, gy) in ((left, (cx - r * 0.40, cy)), (bottom, (cx, cy + r * 0.40))):
        rs = r * 0.19
        if not aod:
            filled = round(frac * 27)
            for i in range(27):
                a = math.radians(-135 + i * 270 / 26)
                if i < filled:
                    cv.color, cv.pen = fg, pen(r, 0.012, 2)
                    radial_line(cv, gx, gy, a, rs - r * 0.050, rs)
                else:
                    cv.color, cv.pen = DIM, pen(r, 0.006, 1)
                    radial_line(cv, gx, gy, a, rs - r * 0.028, rs)
        field_icon(cv, fld, gx, gy - r * 0.070, r * 0.085, fg, 1 if aod else pen(r, 0.010, 1))
        cv.color = fg
        cv.text(gx, gy + r * 0.055, r * 0.14, txt)

    # date
    cv.color = fg
    cv.text(cx + r * 0.625, cy, r * 0.15, date, anchor="rm")

    gmt(cv, cx, cy, gmt_h / 24 * TWO_PI, r, ACCENT, aod)
    lance(cv, cx, cy, ((hh % 12) + mm / 60) / 12 * TWO_PI, r * 0.52, r * 0.085, r, aod, fg)
    lance(cv, cx, cy, (mm + (0 if aod else ss) / 60) / 60 * TWO_PI, r * 0.78, r * 0.072, r, aod, fg)
    if not aod:
        seconds(cv, cx, cy, ss / 60 * TWO_PI, r)
    cap(cv, cx, cy, r, fg, aod)

    img = cv.result()
    # round mask like the real display
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).ellipse([0, 0, size - 1, size - 1], fill=255)
    out = Image.new("RGB", (size, size), "#000000")
    out.paste(img, (0, 0), mask)
    return out


if __name__ == "__main__":
    size = int(sys.argv[1]) if len(sys.argv) > 1 else 390
    outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "preview")
    os.makedirs(outdir, exist_ok=True)
    render(size).save(os.path.join(outdir, "preview_active.png"))
    render(size, aod=True).save(os.path.join(outdir, "preview_aod.png"))
    print("written to", os.path.abspath(outdir))
