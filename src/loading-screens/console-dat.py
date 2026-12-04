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
                if any(l.strip() in ('Flag : LEGAL', 'Flag : LEGAL2') for l in block):
                    while out and not re.match(r'# \d+ - Legal Screen', out[-1]):
                        out.pop()
                    del out[-2:]
                    continue
                main = any(re.match(r'Texture 1 : \d+_\d', l) for l in block)
                if not main:
                    out.extend(block)
                elif first_no is None:
                    first_no = True
                    start = int(out_num[0]) if out_num else 1
                    for i, t in enumerate(textures):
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

# The paintings in the order the PS3 and Xbox 360 show them while the game starts, as captures of
# both show it: warehouse, woman with the lollipop, dominoes, woman at the car, police with the
# shotgun, car with the police car behind it. The PS3 texture file holds the first, third and fourth
# in slots 6_1, 4_1 and 5_1; add-paintings.py puts the other three into 3_1, 7_1 and 9_1, which
# otherwise repeat 1_1, 6_1 and 8_1. In-game loads start at the second, since the boot shows the
# first, and end the in-game loop on the last screen as the PC list does. The boot list loses the
# PC's two legal text screens, which the PS3 capture does not show, and keeps the Rockstar Games,
# Rockstar North and GTA IV logos before the paintings, which FusionFix shows with SkipIntro = 0.
SIX = ['6_1', '3_1', '4_1', '5_1', '7_1', '9_1']
out_num = []
rewrite(sys.argv[1], sys.argv[2], SIX)
out_num = []
rewrite(sys.argv[3], sys.argv[4], SIX[1:] + SIX[:1], {0: 'INITIAL_MAIN', 5: 'LAST_INGAME'})
