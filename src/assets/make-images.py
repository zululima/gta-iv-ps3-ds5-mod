# SPDX-License-Identifier: AGPL-3.0-or-later
# Draws the repository's link card (1280x640) and README banner (1280x400) as SVG,
# then renders each to PNG with rsvg-convert: python3 make-images.py <folder>.
import subprocess, sys, pathlib

out = pathlib.Path(sys.argv[1])
FONT = "Noto Sans"
CHIPS = ["PS3 loading", "PS3 rumble", "PS3 drive-bys", "DualSense triggers", "Xbox triggers"]


def waves(w, h, n=7):
    paths = []
    for i in range(n):
        y = h * (0.42 + i * 0.055)
        a = h * (0.10 + i * 0.012)
        d = (f"M -50 {y:.0f} C {w*0.25:.0f} {y-a:.0f}, {w*0.45:.0f} {y+a:.0f}, {w*0.7:.0f} {y-a*0.4:.0f} "
             f"S {w+50:.0f} {y+a*0.6:.0f}, {w+80:.0f} {y:.0f}")
        op = 0.05 + 0.025 * (n - i)
        paths.append(f'<path d="{d}" fill="none" stroke="#9cc4ff" stroke-opacity="{op:.2f}" stroke-width="{1.6 + i*0.4:.1f}"/>')
    return "\n".join(paths)


def trigger(cx, cy, s):
    # A side view of a DualSense R2 trigger with three resistance arcs in front of it.
    body = (f'<path d="M {cx-60*s:.0f} {cy-70*s:.0f} C {cx+10*s:.0f} {cy-95*s:.0f}, {cx+70*s:.0f} {cy-40*s:.0f}, '
            f'{cx+55*s:.0f} {cy+40*s:.0f} C {cx+48*s:.0f} {cy+75*s:.0f}, {cx+10*s:.0f} {cy+80*s:.0f}, '
            f'{cx-5*s:.0f} {cy+55*s:.0f} C {cx-20*s:.0f} {cy+20*s:.0f}, {cx-40*s:.0f} {cy-20*s:.0f}, '
            f'{cx-60*s:.0f} {cy-70*s:.0f} Z" fill="#e8eef8"/>')
    shade = (f'<path d="M {cx+55*s:.0f} {cy+40*s:.0f} C {cx+48*s:.0f} {cy+75*s:.0f}, {cx+10*s:.0f} {cy+80*s:.0f}, '
             f'{cx-5*s:.0f} {cy+55*s:.0f} C {cx+20*s:.0f} {cy+58*s:.0f}, {cx+40*s:.0f} {cy+45*s:.0f}, '
             f'{cx+55*s:.0f} {cy+40*s:.0f} Z" fill="#b9c6dc"/>')
    label = (f'<text x="{cx+5*s:.0f}" y="{cy+8*s:.0f}" font-family="{FONT}" font-weight="700" '
             f'font-size="{34*s:.0f}" fill="#0d1a33" text-anchor="middle">R2</text>')
    arcs = []
    for i, r in enumerate((95, 125, 155)):
        arcs.append(f'<path d="M {cx-r*0.55*s:.0f} {cy+r*0.62*s:.0f} A {r*s:.0f} {r*s:.0f} 0 0 1 {cx-r*0.95*s:.0f} {cy-r*0.15*s:.0f}" '
                    f'fill="none" stroke="#3d8bff" stroke-opacity="{0.9 - i*0.25:.2f}" stroke-width="{7*s:.1f}" stroke-linecap="round"/>')
    return "\n".join(arcs + [body, shade, label])


def chips(x, y, size, gap, limit):
    parts, cx = [], x
    for c in CHIPS:
        w = len(c) * size * 0.56 + size * 1.4
        if cx + w > limit:
            cx, y = x, y + size * 2.4
        parts.append(f'<rect x="{cx:.0f}" y="{y:.0f}" width="{w:.0f}" height="{size*1.9:.0f}" rx="{size*0.95:.0f}" '
                     f'fill="#ffffff" fill-opacity="0.07" stroke="#9cc4ff" stroke-opacity="0.35"/>')
        parts.append(f'<text x="{cx + w/2:.0f}" y="{y + size*1.28:.0f}" font-family="{FONT}" font-size="{size:.0f}" '
                     f'fill="#d6e2f5" text-anchor="middle">{c}</text>')
        cx += w + gap
    return "\n".join(parts)


def card(w, h, title_size, sub_size, chip_size, tx, ty, trig, lines, limit):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">
<defs><linearGradient id="bg" x1="0" y1="0" x2="1" y2="1">
<stop offset="0" stop-color="#07101f"/><stop offset="0.6" stop-color="#0c1d3d"/><stop offset="1" stop-color="#123a73"/>
</linearGradient></defs>
<rect width="{w}" height="{h}" fill="url(#bg)"/>
{waves(w, h)}
{trigger(*trig)}
<text x="{tx}" y="{ty}" font-family="{FONT}" font-weight="700" font-size="{title_size}" fill="#ffffff">gta-iv-ps3-ds5-mod</text>
{"".join(f'<text x="{tx+3}" y="{ty + sub_size*(1.7 + 1.45*i):.0f}" font-family="{FONT}" font-size="{sub_size}" fill="#c3d3ea">{l}</text>' for i, l in enumerate(lines))}
{chips(tx, ty + sub_size*(1.7 + 1.45*len(lines)) + chip_size*0.6, chip_size, chip_size*0.8, limit)}
</svg>
'''


def render(name, svg, scale):
    (out / f"{name}.svg").write_text(svg)
    subprocess.run(["rsvg-convert", "-z", str(scale), "-o", str(out / f"{name}.png"), str(out / f"{name}.svg")], check=True)


render("social-preview", card(1280, 640, 78, 30, 22, 80, 250, (1080, 300, 1.35),
       ["GTA IV on Linux the PS3 way, plus trigger", "feedback on DualSense and Xbox pads"], 860), 1)
render("readme-banner", card(1280, 400, 64, 25, 20, 70, 165, (1160, 200, 0.85),
       ["GTA IV on Linux the PS3 way, plus trigger feedback on DualSense and Xbox pads"], 1020), 2)
