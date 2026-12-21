"""BathFan perfboard layout -> docs/layout.svg
Usage: python tools/layout.py docs/layout.svg   (no dependencies)

Board: 70x100 mm perfboard = 30 columns (1-30) x 24 rows (A-X), 2.54 mm pitch.
View: TOP (component side). Solder-side traces are drawn semi-transparent "through" the board.
"""
import sys

COLS, ROWS = 30, 24
P = 28                      # px per hole pitch
OX, OY = 90, 150            # board origin (hole 1,A centre at OX+P, OY+P)
W = OX + (COLS + 1) * P + 520
H = OY + (ROWS + 1) * P + 230
C = {'12V': '#d62728', 'GND': '#222222', '5V': '#ff7f0e', '3V3': '#9467bd', 'EN': '#2ca02c',
     'PWM': '#e0b000', 'TACH': '#1f77b4', 'SDA': '#17becf', 'SCL': '#8c564b', 'FAN': '#c2185b', 'G': '#607d8b'}
out = []
add = out.append
ROWL = 'ABCDEFGHIJKLMNOPQRSTUVWX'

def h(col, row):
    """hole centre; row is a letter"""
    return OX + col * P, OY + (ROWL.index(row) + 1) * P

def text(x, y, s, size=12, anchor='start', color='#222', weight='normal', rot=None):
    t = f' transform="rotate({rot} {x} {y})"' if rot else ''
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" fill="{color}" font-weight="{weight}"{t}>{s}</text>')

def trace(pts, color, width=7, op=0.55):
    xy = ' '.join('%d,%d' % h(c, r) for c, r in pts)
    add(f'<polyline points="{xy}" fill="none" stroke="{color}" stroke-width="{width}" stroke-opacity="{op}" '
        'stroke-linecap="round" stroke-linejoin="round"/>')

def jumper(a, b, color, label):
    (x1, y1), (x2, y2) = h(*a), h(*b)
    add(f'<path d="M{x1},{y1} C{x1+60},{y1-40} {x2-60},{y2+40} {x2},{y2}" fill="none" stroke="{color}" '
        'stroke-width="6" stroke-dasharray="12 6" stroke-linecap="round"/>')
    mx, my = (x1 + x2) / 2, (y1 + y2) / 2
    add(f'<rect x="{mx-24}" y="{my-11}" width="48" height="18" rx="4" fill="white" stroke="{color}"/>')
    text(mx, my + 3, label, 11, 'middle', color, '600')

def pad(col, row, color='#b8860b'):
    x, y = h(col, row)
    add(f'<circle cx="{x}" cy="{y}" r="6.5" fill="#f0c674" stroke="{color}" stroke-width="2"/>')

def rect_holes(c1, r1, c2, r2, fill, stroke='#333', rx=4, op=1.0, pad_=0.45):
    x1, y1 = h(c1, r1); x2, y2 = h(c2, r2)
    add(f'<rect x="{x1-pad_*P}" y="{y1-pad_*P}" width="{x2-x1+2*pad_*P}" height="{y2-y1+2*pad_*P}" rx="{rx}" '
        f'fill="{fill}" fill-opacity="{op}" stroke="{stroke}" stroke-width="1.6"/>')

def label(col, row, s, dx=0, dy=0, size=11, color='#111', anchor='middle', weight='700'):
    x, y = h(col, row)
    text(x + dx, y + dy, s, size, anchor, color, weight)

def resistor(a, b, ref, val):
    (x1, y1), (x2, y2) = h(*a), h(*b)
    add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#888" stroke-width="2.5"/>')
    mx, my = (x1 + x2) / 2, (y1 + y2) / 2
    horiz = abs(x2 - x1) >= abs(y2 - y1)
    bw, bh = (max(abs(x2 - x1) - 26, 16), 12) if horiz else (12, max(abs(y2 - y1) - 26, 16))
    add(f'<rect x="{mx-bw/2}" y="{my-bh/2}" width="{bw}" height="{bh}" rx="5" fill="#d8c3a5" stroke="#6b5232"/>')
    pad(*a); pad(*b)
    if horiz:
        text(mx, my - 11, f'{ref} {val}', 11, 'middle', '#5a3e1b', '700')
    else:
        text(mx + 10, my + 4, f'{ref} {val}', 11, 'start', '#5a3e1b', '700')

def standing(a, b, ref, val, side='up'):
    """resistor mounted upright (hairpin) between two close holes"""
    (x1, y1), (x2, y2) = h(*a), h(*b)
    add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#888" stroke-width="2.5"/>')
    add(f'<circle cx="{x1}" cy="{y1}" r="9" fill="#d8c3a5" stroke="#6b5232" stroke-width="1.6"/>')
    pad(*b)
    dy = -14 if side == 'up' else 22
    text((x1 + x2) / 2, (y1 + y2) / 2 + dy, f'{ref} {val}', 11, 'middle', '#5a3e1b', '700')

def to92(pins, ref, part, names, below=True):
    xs = [h(*p)[0] for p in pins]; y = h(*pins[0])[1]
    add(f'<path d="M{xs[0]-11},{y+9} L{xs[-1]+11},{y+9} A 26 20 0 0 0 {xs[0]-11},{y+9} Z" '
        'fill="#333" stroke="#111"/>')
    for p, n in zip(pins, names):
        pad(*p); x, yy = h(*p)
        text(x, yy - 9, n, 10, 'middle', '#fff', '700')
    text((xs[0] + xs[-1]) / 2, y - 24, f'{ref} {part}', 11, 'middle', '#111', '700')

def terminal(pins, ref, names, pitch5=False):
    xs = [h(*p)[0] for p in pins]; y = h(*pins[0])[1]
    extra = 0.75 * P if pitch5 else 0.5 * P
    add(f'<rect x="{xs[0]-extra}" y="{y-0.9*P}" width="{xs[-1]-xs[0]+2*extra}" height="{1.35*P}" rx="3" '
        'fill="#3b7dd8" stroke="#1f4e8c" stroke-width="1.5"/>')
    for p, n in zip(pins, names):
        pad(*p); x, yy = h(*p)
        text(x, y - 0.9 * P - 6 - (12 if (len(pins) == 2 and not pitch5 and p == pins[1]) else 0), n, 10, 'middle', '#1f4e8c', '700')
    text((xs[0] + xs[-1]) / 2, y + 0.45 * P + 22, ref, 11, 'middle', '#1f4e8c', '700')

# =========================================================================== canvas
add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
    'font-family="DejaVu Sans, Segoe UI, Helvetica, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="white"/>')
text(30, 40, 'BathFan — perfboard layout (70×100 mm, 30×24 holes)', 22, weight='700')
text(30, 64, 'TOP VIEW, component side. Coloured bands = solder-side traces (bridges / bare wire), seen through the board. '
     'Dashed = insulated wires on the component side.', 13, color='#555')
text(30, 84, 'Cable terminals face the top edge; the NodeMCU USB port faces the right edge.', 13, color='#555')

# board
bx1, by1 = h(1, 'A'); bx2, by2 = h(COLS, 'X')
add(f'<rect x="{bx1-P}" y="{by1-P}" width="{bx2-bx1+2*P}" height="{by2-by1+2*P}" rx="10" fill="#e8d7a6" stroke="#9c8a54" stroke-width="2"/>')
for c in range(1, COLS + 1):
    x, _ = h(c, 'A')
    text(x, by1 - P - 8, str(c), 10, 'middle', '#7a6a3a')
    text(x, by2 + P + 16, str(c), 10, 'middle', '#7a6a3a')
for r in ROWL:
    _, y = h(1, r)
    text(bx1 - P - 12, y + 4, r, 10, 'middle', '#7a6a3a')
    text(bx2 + P + 12, y + 4, r, 10, 'middle', '#7a6a3a')
for c in range(1, COLS + 1):
    for r in ROWL:
        x, y = h(c, r)
        add(f'<circle cx="{x}" cy="{y}" r="3.2" fill="#fff8e1" stroke="#b49b5c" stroke-width="1"/>')

# =========================================================================== solder-side traces
T = trace
# ---- power
T([(1, 'R'), (7, 'R')], C['12V'], 9)                                   # J1+ / C1+ / U2 IN
T([(1, 'T'), (8, 'T')], C['GND'], 9)                                   # J1- / C1-
T([(8, 'J'), (8, 'W'), (25, 'W'), (25, 'V')], C['GND'], 7)             # GND spine -> U2 GND, Q2 E, R3, NodeMCU GND
T([(9, 'R'), (9, 'U'), (30, 'U'), (30, 'V')], C['5V'], 7)              # U2 OUT -> NodeMCU VIN
# ---- fan power switch
T([(8, 'F'), (8, 'H')], C['12V'], 9)                                   # Q1 S / R1 / W1
T([(7, 'F'), (7, 'E'), (2, 'E'), (2, 'A')], C['FAN'], 9)               # Q1 D -> D1 K -> J2a FAN+
T([(4, 'A'), (4, 'D')], C['GND'], 9)                                   # J2a FAN GND / D1 A / W2
T([(6, 'F'), (6, 'J')], C['G'], 6)                                     # Q1 gate / R1 / Q2 C
T([(7, 'J'), (7, 'L')], C['EN'], 6)                                    # Q2 B / R2 / R3
T([(11, 'K'), (11, 'N'), (25, 'N'), (25, 'M')], C['EN'], 6)            # R2 -> D7 (FAN_EN)
# ---- sensor J3
T([(17, 'A'), (17, 'M')], C['SCL'], 6)
T([(18, 'A'), (18, 'M')], C['SDA'], 6)
T([(20, 'A'), (20, 'L'), (21, 'L'), (21, 'M')], C['3V3'], 6)
T([(21, 'A'), (21, 'J'), (22, 'J'), (22, 'M')], C['GND'], 6)
# ---- tach
T([(24, 'M'), (24, 'F'), (27, 'F'), (27, 'A')], C['TACH'], 6)          # D6 -> J2b TACH (R6 at 27,D)
T([(30, 'M'), (30, 'D'), (29, 'D')], C['3V3'], 6)                      # 3V3 -> R6
# ---- PWM
T([(23, 'M'), (23, 'J')], C['PWM'], 6)                                 # D5 -> R4
T([(27, 'H'), (27, 'K')], C['G'], 6)                                   # Q3 gate / R4 / R5
T([(28, 'H'), (28, 'A')], C['PWM'], 6)                                 # Q3 D -> J2b PWM
T([(26, 'H'), (26, 'L'), (29, 'L'), (29, 'M')], C['GND'], 6)           # Q3 S / R5 -> NodeMCU GND

# =========================================================================== components
# NodeMCU socket (two 1x15 female headers, rows M and V, cols 16-30)
top = ['D0', 'D1', 'D2', 'D3', 'D4', '3V3', 'GND', 'D5', 'D6', 'D7', 'D8', 'RX', 'TX', 'GND', '3V3']
bot = ['A0', 'RSV', 'RSV', 'SD3', 'SD2', 'SD1', 'CMD', 'SD0', 'CLK', 'GND', '3V3', 'EN', 'RST', 'GND', 'VIN']
x1, y1 = h(16, 'M'); x2, y2 = h(30, 'V')
add(f'<rect x="{x1-3.0*P}" y="{y1-0.75*P}" width="{x2-x1+5.4*P}" height="{y2-y1+1.5*P}" rx="8" '
    'fill="#1f1f1f" fill-opacity="0.16" stroke="#111" stroke-width="2" stroke-dasharray="6 4"/>')
for i, n in enumerate(top):
    rect_holes(16 + i, 'M', 16 + i, 'M', '#222', '#000', 2, 1, 0.42); pad(16 + i, 'M')
    label(16 + i, 'M', n, 0, 24, 9, '#000')
for i, n in enumerate(bot):
    rect_holes(16 + i, 'V', 16 + i, 'V', '#222', '#000', 2, 1, 0.42); pad(16 + i, 'V')
    label(16 + i, 'V', n, 0, -15, 9, '#000')
cx = (h(16, 'M')[0] + h(30, 'M')[0]) / 2; cy = (h(16, 'M')[1] + h(16, 'V')[1]) / 2
text(cx, cy - 6, 'U1  NodeMCU v1.0', 16, 'middle', '#111', '700')
text(cx, cy + 14, 'on 2× 1×15 female headers · antenna ← · USB →', 11, 'middle', '#333')
text(h(30, 'Q')[0] + 3.2 * P, cy + 4, 'USB', 11, 'middle', '#111', '700', rot=90)

# J1 power in (5 mm), left edge
add(f'<rect x="{h(1,"R")[0]-0.9*P}" y="{h(1,"R")[1]-0.6*P}" width="{1.35*P}" height="{2*P+1.2*P}" rx="3" fill="#3b7dd8" stroke="#1f4e8c" stroke-width="1.5"/>')
pad(1, 'R'); pad(1, 'T')
label(1, 'R', '+12V', 22, -10, 9, '#1f4e8c', 'start'); label(1, 'T', 'GND', 22, 16, 9, '#1f4e8c', 'start')
label(1, 'Q', 'J1', 0, -6, 12, '#1f4e8c')

# C1
x, y = h(4, 'S')
add(f'<circle cx="{x}" cy="{y}" r="{1.15*P}" fill="#1f4e8c" stroke="#0d2a52" stroke-width="1.5"/>')
add(f'<rect x="{x+0.55*P}" y="{y-1.0*P}" width="7" height="{2.0*P}" fill="#cfd8dc" fill-opacity="0.8"/>')
pad(4, 'R'); pad(4, 'T')
label(4, 'R', '+', -14, 4, 13, '#fff'); label(4, 'U', 'C1 100µF', 0, 4, 10, '#1f4e8c')

# U2 7805-pinout buck (standing module)
rect_holes(7, 'R', 9, 'R', '#2e7d32', '#1b5e20', 3, 1, 0.55)
for c, n in [(7, 'IN'), (8, 'G'), (9, 'OUT')]:
    pad(c, 'R'); label(c, 'R', n, 0, 24, 9, '#1b5e20')
label(8, 'R', 'U2 5V buck', 0, -18, 11, '#1b5e20')

# J2a fan power (5 mm), top-left
terminal([(2, 'A'), (4, 'A')], 'J2a', ['FAN+', 'FAN−'], True)
# D1 (standing / hairpin, band = cathode on FAN+)
x1_, y1_ = h(2, 'C'); x2_, y2_ = h(4, 'C')
add(f'<line x1="{x1_}" y1="{y1_}" x2="{x2_}" y2="{y2_}" stroke="#888" stroke-width="3"/>')
add(f'<circle cx="{x1_}" cy="{y1_}" r="10" fill="#222" stroke="#000"/>')
add(f'<rect x="{x1_-10}" y="{y1_-3}" width="20" height="6" fill="#ddd"/>')
pad(4, 'C'); label(3, 'D', 'D1', 0, 4, 11, '#111')

# Q1 FQP27P06, TO-220 standing, tab + heatsink toward the top edge
xg, yg = h(6, 'F'); xs_, _ = h(8, 'F')
add(f'<rect x="{xg-0.6*P}" y="{yg-3.6*P}" width="{xs_-xg+1.2*P}" height="{1.6*P}" rx="3" fill="#9e9e9e" stroke="#555" stroke-width="1.5"/>')
for k in range(7):
    add(f'<line x1="{xg-0.6*P+6+k*((xs_-xg+1.2*P-12)/6)}" y1="{yg-3.6*P}" x2="{xg-0.6*P+6+k*((xs_-xg+1.2*P-12)/6)}" y2="{yg-2.0*P}" stroke="#777" stroke-width="1"/>')
text((xg + xs_) / 2, yg - 2.7 * P + 4, 'heatsink', 10, 'middle', '#333', '700')
add(f'<rect x="{xg-0.7*P}" y="{yg-1.9*P}" width="{xs_-xg+1.4*P}" height="{1.3*P}" rx="2" fill="#333" stroke="#111"/>')
text((xg + xs_) / 2, yg - 1.1 * P, 'Q1 FQP27P06', 10, 'middle', '#fff', '700')
for c, n in [(6, 'G'), (7, 'D'), (8, 'S')]:
    pad(c, 'F'); label(c, 'F', n, 0, 22, 10)

standing((6, 'H'), (8, 'H'), 'R1', '10k', 'up')
to92([(6, 'J'), (7, 'J'), (8, 'J')], 'Q2', 'BC547', ['C', 'B', 'E'])
resistor((7, 'K'), (11, 'K'), 'R2', '1k')
standing((7, 'L'), (8, 'L'), 'R3', '10k', 'down')

# J2b fan signals (2.54), J3 sensor (2.54, 5P)
terminal([(27, 'A'), (28, 'A')], 'J2b', ['TACH', 'PWM'])
terminal([(17, 'A'), (18, 'A'), (19, 'A'), (20, 'A'), (21, 'A')], 'J3 sensor', ['SCL', 'SDA', 'n/c', '3V3', 'GND'])

# tach pull-up
standing((29, 'D'), (27, 'D'), 'R6', '10k', 'down')
# PWM driver
to92([(26, 'H'), (27, 'H'), (28, 'H')], 'Q3', 'BS170', ['S', 'G', 'D'])
resistor((23, 'J'), (27, 'J'), 'R4', '100Ω')
standing((26, 'K'), (27, 'K'), 'R5', '100k', 'down')

# =========================================================================== jumpers (component side)
jumper((2, 'R'), (8, 'G'), C['12V'], 'W1')
jumper((4, 'D'), (2, 'T'), C['GND'], 'W2')

# =========================================================================== legend
LX = OX + (COLS + 1) * P + 50
ly = OY + 10
text(LX, ly, 'Solder-side traces', 14, weight='700'); ly += 24
for n, col, d in [('+12V', C['12V'], 'thick: fan current'), ('FAN+12V', C['FAN'], 'thick: switched fan +'),
                  ('GND', C['GND'], ''), ('+5V', C['5V'], 'U2 → VIN'), ('3V3', C['3V3'], ''),
                  ('FAN_EN', C['EN'], 'D7 → R2 → Q2'), ('Gate nodes', C['G'], 'Q1 / Q3 gates'),
                  ('PWM', C['PWM'], 'D5 → R4, Q3 → J2b'), ('TACH', C['TACH'], 'J2b → D6, R6'),
                  ('SDA', C['SDA'], 'D2'), ('SCL', C['SCL'], 'D1')]:
    add(f'<line x1="{LX}" y1="{ly-4}" x2="{LX+34}" y2="{ly-4}" stroke="{col}" stroke-width="7" stroke-opacity="0.55" stroke-linecap="round"/>')
    text(LX + 44, ly, n, 12, weight='600'); text(LX + 150, ly, d, 11, color='#666'); ly += 22
ly += 10
text(LX, ly, 'Component-side wires (insulated)', 14, weight='700'); ly += 24
for n, col, d in [('W1', C['12V'], '+12V: 2R → 8G (Q1 source), 0.75 mm²'),
                  ('W2', C['GND'], 'FAN GND: 4D → 2T, 0.75 mm²')]:
    add(f'<line x1="{LX}" y1="{ly-4}" x2="{LX+34}" y2="{ly-4}" stroke="{col}" stroke-width="6" stroke-dasharray="10 5"/>')
    text(LX + 44, ly, n, 12, weight='600'); text(LX + 80, ly, d, 11, color='#444'); ly += 22
ly += 14
notes = ['Build tips',
         '• Thick bands carry 3–4 A: lay bare 0.75 mm² copper',
         '  wire along them and solder every hole.',
         '• Thin bands: solder bridges or bare 0.5 mm wire.',
         '• Resistors and the D1 hairpin straddle traces they',
         '  don\'t connect to (e.g. R2 over the GND spine).',
         '• Keep holes 8I, 21K and 22J–23J unbridged: they',
         '  separate different nets.',
         '• D1 1N5822: band (cathode) in 2C, anode in 4C.',
         '  Its leads are thick: you may need to drill to 1.3 mm.',
         '• Q2/Q3: match the letters printed at their pads.',
         '  BS170 is D-G-S, so mount it flat-side toward row A',
         '  with S at 26H.',
         '• Check with a multimeter before plugging in U1:',
         '  12V–GND, 5V–GND, 3V3–GND must not be shorted.']
for i, n in enumerate(notes):
    text(LX, ly, n, 13 if i == 0 else 11, weight='700' if i == 0 else 'normal', color='#222' if i == 0 else '#444'); ly += 18

add('</svg>')
open(sys.argv[1], 'w').write('\n'.join(out))
