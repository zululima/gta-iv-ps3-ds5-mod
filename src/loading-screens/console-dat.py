# SPDX-License-Identifier: AGPL-3.0-or-later
import re, sys

FLAGS = {0: 'INITIAL_MAIN', 2: 'LAST_INGAME'}

def entry(n, label, tex, flag):
    return f'''#
# {n} - Main Screen{label}
#

[BEGIN]

Flag : {flag}

Objects : 1

Duration : 8000

Fade : IN_OUT

Texture 1 : {tex} BEFORE

StartTime 1 : 0

EndTime 1 : 8000

MoveTime 1 : 20

ScaleTime 1 : 20

StartPos 1 : 0.5 0.5

MoveAmount 1 : 0.000 0.000

StartSize 1 : 1.0 1.0

ScaleAmount 1 : 0.0001 0.0001

[END]


'''

def multi(n, label, texs, flag):
    k = len(texs)
    o = f"#\n# {n} - Main Screen{label}\n#\n\n[BEGIN]\n\nFlag : {flag}\n\nObjects : {k}\n\nDuration : {8000 * k}\n\nFade : IN_OUT\n\n"
    o += "".join(f"Texture {i + 1} : {t} BEFORE\n" for i, t in enumerate(texs)) + "\n"
    o += "".join(f"StartTime {i + 1} : {8000 * i}\n" for i in range(k)) + "\n"
    o += "".join(f"EndTime {i + 1} : {8000 * (i + 1)}\n" for i in range(k)) + "\n"
    for key, val in (("MoveTime", "20"), ("ScaleTime", "20"), ("StartPos", "0.5 0.5"), ("MoveAmount", "0.000 0.000"),
                     ("StartSize", "1.0 1.0"), ("ScaleAmount", "0.0001 0.0001")):
        o += "".join(f"{key} {i + 1} : {val}\n" for i in range(k)) + "\n"
    return o + "[END]\n\n\n"

def rewrite(src, dst, textures, flags=FLAGS):
    lines = open(src, newline='').read().replace('\r\n', '\n').split('\n')
    out, block, in_block, first_no = [], [], False, None
    for line in lines:
        if line.startswith('['):
            if line.strip() in ('[16:9]', '[4:3]'):
                first_no = None
        if line.strip() == '[BEGIN]':
            in_block, block = True, [line]
            continue
        if in_block:
            block.append(line)
            if line.strip() == '[END]':
                in_block = False
                main = any(re.match(r'Texture 1 : \d+_\d', l) for l in block)
                if not main:
                    out.extend(block)
                elif first_no is None:
                    first_no = True
                    start = int(out_num[0]) if out_num else 1
                    for i, t in enumerate(textures):
                        if isinstance(t, list):
                            out.append(multi(start + i, i + 1, t, flags.get(i, 'NONE')))
                        else:
                            out.append(entry(start + i, i + 1, t, flags.get(i, 'NONE')))
            continue
        m = re.match(r'# (\d+) - Main Screen', line)
        if m:
            out_num = [m.group(1)] if first_no is None else out_num
            if out and out[-1] == '#':
                out.pop()
            continue
        if first_no and line == '#' and out and out[-1].endswith('\n\n'):
            continue
        out.append(line)
    open(dst, 'w', newline='').write('\r\n'.join(out).replace('\n', '\r\n').replace('\r\r\n', '\r\n'))

# Console numbering of Rockstar's loadingscreens_360.wtd (loadscreen01..06) mapped to the slots
# that hold the same paintings in the PS3 texture file: dominoes, woman at the car, diner, car with
# the gun, car with the badge, warehouse. In-game loads start at the second, since the boot shows the
# first, and end the in-game loop on the last screen as the PC list does.
SIX = ['4_1', '5_1', '8_1', '2_1', '1_1', '6_1']
FIRST3 = len(sys.argv) > 5 and sys.argv[5] == 'first3'
out_num = []
rewrite(sys.argv[1], sys.argv[2], [SIX[:3], *SIX[3:]] if FIRST3 else SIX)
out_num = []
rewrite(sys.argv[3], sys.argv[4], [SIX[:3], '2_1', '1_1'] if FIRST3 else SIX[1:] + SIX[:1],
        FLAGS if FIRST3 else {0: 'INITIAL_MAIN', 5: 'LAST_INGAME'})
