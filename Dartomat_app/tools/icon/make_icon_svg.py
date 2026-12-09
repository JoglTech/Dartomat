#!/usr/bin/env python3
"""Writes dartomat.svg, the source of the app icon.

A stylized dartboard on a dark rounded square (macOS "squircle"-ish grid:
1024 canvas, 824 px tile). Edit the constants below and run build_icons.sh
to regenerate every platform's icon files from it.
"""
import math
from pathlib import Path

SIZE = 1024
TILE = 824                      # macOS icon grid: content tile inside the canvas
TILE_RADIUS = 185
CX = CY = SIZE / 2
R = 300                         # outer edge of the double ring

BACKGROUND_TOP = "#2a2f3a"
BACKGROUND_BOTTOM = "#121418"
BLACK = "#1d1d1d"
CREAM = "#efe2c4"
RED = "#d32f2f"
GREEN = "#1f8a4c"
SURROUND = "#0b0b0b"

# Ring radii as fractions of R (slightly exaggerated, like the in-app board,
# so the rings stay visible at small icon sizes).
R_INNER_BULL = 0.09
R_OUTER_BULL = 0.19
R_TREBLE_IN = 0.52
R_TREBLE_OUT = 0.64
R_DOUBLE_IN = 0.86


def polar(radius, degrees):
    a = math.radians(degrees)
    return CX + radius * math.cos(a), CY + radius * math.sin(a)


def segment(r_in, r_out, a0, a1, color):
    x0, y0 = polar(r_out, a0)
    x1, y1 = polar(r_out, a1)
    x2, y2 = polar(r_in, a1)
    x3, y3 = polar(r_in, a0)
    return (f'<path d="M{x0:.2f},{y0:.2f} A{r_out:.2f},{r_out:.2f} 0 0 1 {x1:.2f},{y1:.2f} '
            f'L{x2:.2f},{y2:.2f} A{r_in:.2f},{r_in:.2f} 0 0 0 {x3:.2f},{y3:.2f} Z" fill="{color}"/>')


def main():
    margin = (SIZE - TILE) / 2
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE}" height="{SIZE}" viewBox="0 0 {SIZE} {SIZE}">',
        '<defs>',
        f'<linearGradient id="bg" x1="0" y1="0" x2="0" y2="1">'
        f'<stop offset="0" stop-color="{BACKGROUND_TOP}"/><stop offset="1" stop-color="{BACKGROUND_BOTTOM}"/></linearGradient>',
        '</defs>',
        f'<rect x="{margin}" y="{margin}" width="{TILE}" height="{TILE}" rx="{TILE_RADIUS}" fill="url(#bg)"/>',
        f'<circle cx="{CX}" cy="{CY}" r="{R * 1.13:.2f}" fill="{SURROUND}"/>',
    ]
    for i in range(20):
        a0 = -99 + i * 18
        a1 = a0 + 18
        even = i % 2 == 0
        single = BLACK if even else CREAM
        scoring = RED if even else GREEN
        parts.append(segment(R * R_OUTER_BULL, R * R_TREBLE_IN, a0, a1, single))
        parts.append(segment(R * R_TREBLE_IN, R * R_TREBLE_OUT, a0, a1, scoring))
        parts.append(segment(R * R_TREBLE_OUT, R * R_DOUBLE_IN, a0, a1, single))
        parts.append(segment(R * R_DOUBLE_IN, R, a0, a1, scoring))
    parts.append(f'<circle cx="{CX}" cy="{CY}" r="{R * R_OUTER_BULL:.2f}" fill="{GREEN}"/>')
    parts.append(f'<circle cx="{CX}" cy="{CY}" r="{R * R_INNER_BULL:.2f}" fill="{RED}"/>')
    parts.append('</svg>')

    out = Path(__file__).with_name("dartomat.svg")
    out.write_text("\n".join(parts) + "\n")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
