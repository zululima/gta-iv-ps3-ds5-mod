# SPDX-License-Identifier: AGPL-3.0-or-later
# Draws how R2 pushes back per weapon, from the effects src/plugins/ps5-triggers sends, as an
# animated GIF: python3 make-trigger-effects.py <folder>. Needs rsvg-convert and Pillow.
import math, pathlib, subprocess, sys, tempfile
from PIL import Image

out = pathlib.Path(sys.argv[1])
FONT = "Noto Sans"
W, H = 1200, 890
BG, TEXT, TEXT2, MUTED, GRID, BASE = "#0d1b33", "#eef3fb", "#b4c3da", "#8396b5", "#1d3153", "#566b8f"
RESIST, PULSE = "#3987e5", "#d95926"
X0, X1 = 360, 1150
LEVEL, AMP = 24, 16
FRAME = 40

# Effect positions as weapon() of ps5-triggers.c sends them, and the R2 reading (0 to 255) at which a
# test in the game saw each section end give way. Positions below 0x90 are placed on a line from 0.
MEASURED = [(0, 0), (0x90, 171), (0xA0, 205), (0xB0, 225), (255, 255)]
FIRE = 232
EFFECTS = [("Pistols", 0x60, 0x90), ("Shotguns", 0x50, 0xA0), ("Sniper rifles", 0x70, 0xB0),
           ("Rocket launcher", 0x90, 0xB0), ("Automatic guns", 0x28, None)]


def r2(p):
    for (a, ra), (b, rb) in zip(MEASURED, MEASURED[1:]):
        if p <= b:
            return ra + (rb - ra) * (p - a) / (b - a)


CLICKS = [(n, r2(s), r2(e) if e else None) for n, s, e in EFFECTS]
# shotGap() of ps5-triggers.c: each bullet pulses R2 at 2000/gap Hz for gap/2 ms.
AUTOS = [("Submachine guns", 66), ("Assault rifles", 133), ("Flamethrower, minigun", 36)]
T0, T1 = -60, 400
YA, YB, ROW = 214, 632, 56


def pct(p):
    return round(p * 100 / 255)


def xa(p):
    return X0 + (X1 - X0) * p / 255


def xb(t):
    return X0 + (X1 - X0) * (t - T0) / (T1 - T0)


def text(x, y, s, size, fill=TEXT, bold=False, anchor="start", opacity=1):
    weight = ' font-weight="700"' if bold else ""
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-family="{FONT}" font-size="{size}"{weight} fill="{fill}" '
            f'text-anchor="{anchor}" opacity="{opacity:.2f}">{s}</text>')


def line(x1, y1, x2, y2, stroke, width, extra=""):
    return (f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{stroke}" '
            f'stroke-width="{width}" stroke-linecap="round"{extra}/>')


def bar(x0, x1, top, base, r=4):
    return (f'<path d="M {x0:.1f} {base} V {top + r} Q {x0:.1f} {top} {x0 + r:.1f} {top} H {x1 - r:.1f} '
            f'Q {x1:.1f} {top} {x1:.1f} {top + r} V {base} Z" fill="{RESIST}"/>')


def wave(t0, length, base):
    pts = []
    for i in range(33):
        t = t0 + length * i / 32
        pts.append(f"{xb(t):.1f},{base - AMP * math.sin(2 * math.pi * i / 32):.1f}")
    return f'<polyline points="{" ".join(pts)}" fill="none" stroke="{PULSE}" stroke-width="2.5" stroke-linejoin="round"/>'


def a_base(i):
    return YA + i * ROW + 40


def b_base(i):
    return YB + i * ROW + 34


def a_shapes():
    parts = []
    for i, (_, s, e) in enumerate(CLICKS):
        base = a_base(i)
        parts.append(bar(xa(s), xa(e if e else 255), base - LEVEL, base))
        if e:
            parts.append(line(xa(e), base - LEVEL - 7, xa(e), base, TEXT, 2.5))
    return "".join(parts)


def b_shapes():
    parts = []
    for i, (_, gap) in enumerate(AUTOS):
        base = b_base(i)
        parts.append(bar(xb(T0), xb(0), base - LEVEL, base))
        k = 0
        while k * gap < T1:
            parts.append(wave(k * gap, gap // 2, base))
            k += 1
    return "".join(parts)


def b_level(gap, base, t):
    if t < 0:
        return base - LEVEL
    dt = t % gap
    return base - AMP * math.sin(2 * math.pi * dt / (gap // 2)) if dt < gap // 2 else base


def static():
    p = [f'<rect width="{W}" height="{H}" fill="{BG}"/>',
         text(40, 52, "How R2 pushes back, per weapon", 30, bold=True),
         text(40, 84, "R2's own spring always pushes back. The effects add the lightest level on top: "
              "force 0, vibration strength 1.", 17, TEXT2)]
    lx = 40
    p.append(line(lx, 129, lx + 34, 129, BASE, 2))
    p.append(text(lx + 44, 128, "R2's own spring only", 16, TEXT2))
    lx += 230
    p.append(bar(lx, lx + 34, 112, 130))
    p.append(text(lx + 44, 128, "Light resistance on top", 16, TEXT2))
    lx += 250
    p.append(line(lx + 10, 110, lx + 10, 130, TEXT, 2.5))
    p.append(text(lx + 24, 128, "Click: the resistance gives way", 16, TEXT2))
    lx += 300
    p.append(f'<polyline points="{" ".join(f"{lx + 34 * i / 16:.1f},{121 - 8 * math.sin(2 * math.pi * i / 16):.1f}" for i in range(17))}" '
             f'fill="none" stroke="{PULSE}" stroke-width="2.5"/>')
    p.append(text(lx + 44, 128, "Pulse, one per bullet", 16, TEXT2))

    p.append(text(40, 178, "Pressing R2: resistance by how far it is pressed in", 20, bold=True))
    last = YA + len(CLICKS) * ROW
    for q in (0, 64, 128, 191, 255):
        p.append(line(xa(q), YA, xa(q), last, GRID, 1))
        p.append(text(xa(q), last + 22, f"{pct(q)}%", 15, MUTED, anchor="middle"))
    p.append(text(40, last + 22, "R2 pressed in", 15, MUTED))
    fire_end = a_base(len(CLICKS) - 2) + 6
    p.append(line(xa(FIRE), YA, xa(FIRE), fire_end, TEXT, 2, ' stroke-dasharray="5 5"'))
    p.append(text(xa(FIRE), last + 22, "game fires", 15, TEXT, True, "middle"))
    p.append(text(40, last + 48, "Clicks and where the game fires measured in GTA IV; "
                  "where each resistance starts is placed between them.", 15, MUTED))
    for i, (name, s, e) in enumerate(CLICKS):
        top = YA + i * ROW
        p.append(text(40, top + 24, name, 18))
        p.append(text(40, top + 45, f"resists from about {pct(s)}%, clicks at {pct(e)}%" if e
                      else f"from about {pct(s)}%, until the first bullet", 15, TEXT2))
        p.append(line(X0, a_base(i), X1, a_base(i), BASE, 2))

    p.append(text(40, 572, "Holding R2 on an automatic gun: spring only, with one pulse per bullet", 20, bold=True))
    p.append(text(40, 598, "Shown 10 times slower. The light resistance comes back 400 ms after the last bullet.",
                  15, TEXT2))
    last = YB + len(AUTOS) * ROW
    for t in (0, 100, 200, 300, 400):
        p.append(line(xb(t), YB, xb(t), last, GRID, 1))
        p.append(text(xb(t), last + 22, f"{t} ms", 15, MUTED, anchor="middle"))
    p.append(text(40, last + 22, "After the first bullet", 15, MUTED))
    for i, (name, gap) in enumerate(AUTOS):
        top = YB + i * ROW
        p.append(text(40, top + 24, name, 18))
        p.append(text(40, top + 45, f"{2000 // gap} Hz for {gap // 2} ms, every {gap} ms", 15, TEXT2))
        p.append(line(X0, b_base(i), X1, b_base(i), BASE, 2))

    p.append(text(40, 866, "Spring only: unarmed, melee weapons, grenades, molotovs, an empty clip, vehicles, menus, "
                  "cutscenes, and L2 always.", 15, TEXT2))
    return "".join(p)


STATIC = static()


def frame(a=None, b=None):
    defs = f'<defs><g id="a">{a_shapes()}</g><g id="b" clip-path="url(#pb)">{b_shapes()}</g>'
    defs += f'<clipPath id="pb"><rect x="{X0}" y="0" width="{X1 - X0}" height="{H}"/></clipPath>'
    body = []
    if a:
        defs += f'<clipPath id="ca"><rect x="0" y="0" width="{xa(a["reveal"]):.1f}" height="{H}"/></clipPath>'
        body += ['<use href="#a" opacity="0.35"/>', '<use href="#a" clip-path="url(#ca)"/>']
    else:
        body.append('<use href="#a"/>')
    if b:
        defs += f'<clipPath id="cb"><rect x="0" y="0" width="{xb(b["t"]):.1f}" height="{H}"/></clipPath>'
        body += ['<use href="#b" opacity="0.35"/>', '<use href="#b" clip-path="url(#cb)"/>']
    else:
        body.append('<use href="#b"/>')

    if a:
        m = a["marker"]
        x = xa(m)
        body.append(line(x, YA - 6, x, YA + len(CLICKS) * ROW, TEXT, 2, ' opacity="0.8"'))
        body.append(text(min(max(x, X0 + 40), X1 - 40), YA - 12, f"R2 {pct(m)}%", 15, TEXT, True, "middle"))
        for i, (_, s, e) in enumerate(CLICKS):
            base = a_base(i)
            y = base - LEVEL if s <= m <= (e or 255) else base
            body.append(f'<circle cx="{x:.1f}" cy="{y}" r="6" fill="{TEXT}" stroke="{BG}" stroke-width="2"/>')
        for i, opacity in a["clicks"].items():
            e = CLICKS[i][2]
            body.append(text(xa(e) - 6, a_base(i) - LEVEL - 6, "click", 15, TEXT, True, "end", opacity))
    if b:
        t = b["t"]
        x = xb(t)
        body.append(line(x, YB - 6, x, YB + len(AUTOS) * ROW, TEXT, 2, ' opacity="0.8"'))
        label = "R2 held, no bullet yet" if t < 0 else f"{t:.0f} ms"
        body.append(text(min(max(x, X0 + 80), X1 - 40), YB - 12, label, 15, TEXT, True, "middle"))
        for i, (_, gap) in enumerate(AUTOS):
            y = b_level(gap, b_base(i), t)
            body.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="6" fill="{TEXT}" stroke="{BG}" stroke-width="2"/>')
    defs += "</defs>"
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
            f'{defs}{STATIC}{"".join(body)}</svg>')


def ease(u):
    return u * u * (3 - 2 * u)


def timeline():
    frames = [(frame(), 1500)]
    press = [255 * ease(i / 39) for i in range(40)] + [255] * 12
    release = [255 * (1 - ease(i / 24)) for i in range(25)]
    crossed = {}
    for f, m in enumerate(press + release):
        reveal = m if f < 40 else 255
        clicks = {}
        for i, (_, s, e) in enumerate(CLICKS):
            if e and f < 40 and m >= e and i not in crossed:
                crossed[i] = f
            j = f - crossed.get(i, -99)
            if 0 <= j < 15:
                clicks[i] = 1 if j < 9 else 1 - (j - 8) / 7
        frames.append((frame(a={"marker": m, "reveal": reveal, "clicks": clicks}), FRAME))
    frames.append((frame(), 600))
    for i in range(115):
        frames.append((frame(b={"t": T0 + (T1 - T0) * i / 114}), FRAME))
    frames.append((frame(b={"t": T1}), 600))
    return frames


with tempfile.TemporaryDirectory() as tmp:
    images, durations = [], []
    for n, (svg, ms) in enumerate(timeline()):
        src, png = pathlib.Path(tmp, f"{n}.svg"), pathlib.Path(tmp, f"{n}.png")
        src.write_text(svg)
        subprocess.run(["rsvg-convert", "-o", str(png), str(src)], check=True)
        images.append(Image.open(png).convert("RGB"))
        durations.append(ms)
    sample = Image.new("RGB", (W, H * 6))
    for k, n in enumerate(range(0, len(images), len(images) // 6)):
        if k < 6:
            sample.paste(images[n], (0, H * k))
    palette = sample.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    frames = [im.quantize(palette=palette, dither=Image.Dither.NONE) for im in images]
    frames[0].save(out / "trigger-effects.gif", save_all=True, append_images=frames[1:], duration=durations,
                   loop=0, disposal=1)
