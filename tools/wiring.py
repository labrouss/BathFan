"""BathFan connection (wiring) diagram -> docs/wiring.svg
Usage: python tools/wiring.py docs/wiring.svg   (no dependencies)"""
import sys

W, H = 1600, 880
C = {  # wire colours
    '12V': '#d62728', 'GND': '#222222', '5V': '#ff7f0e', '3V3': '#9467bd',
    'EN': '#2ca02c', 'PWM': '#e0b000', 'TACH': '#1f77b4', 'SDA': '#17becf', 'SCL': '#8c564b',
}
out = []
def add(s): out.append(s)

def box(x, y, w, h, title='', sub='', fill='#f7f7f7', stroke='#444', rx=8, dash=False, tsize=15):
    d = ' stroke-dasharray="8 5"' if dash else ''
    add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}" stroke="{stroke}" stroke-width="1.6"{d}/>')
    if title:
        add(f'<text x="{x + w/2}" y="{y + 22}" text-anchor="middle" font-size="{tsize}" font-weight="600">{title}</text>')
    for i, line in enumerate(sub.split('\n') if sub else []):
        add(f'<text x="{x + w/2}" y="{y + 42 + i*16}" text-anchor="middle" font-size="12" fill="#555">{line}</text>')

def text(x, y, s, size=12, anchor='start', color='#222', weight='normal'):
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" fill="{color}" font-weight="{weight}">{s}</text>')

def wire(pts, color, width=3.2, label=None, lpos=0, loff=(6, -6)):
    p = ' '.join(f'{x},{y}' for x, y in pts)
    add(f'<polyline points="{p}" fill="none" stroke="{color}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"/>')
    if label:
        x, y = pts[lpos]
        text(x + loff[0], y + loff[1], label, 11, color=color, weight='600')

def pin(x, y, name, side='left', color='#444'):
    add(f'<circle cx="{x}" cy="{y}" r="4.5" fill="white" stroke="{color}" stroke-width="1.8"/>')
    if side == 'left':
        text(x + 9, y + 4, name, 11)
    else:
        text(x - 9, y + 4, name, 11, anchor='end')

def dot(x, y, color):
    add(f'<circle cx="{x}" cy="{y}" r="4.5" fill="{color}"/>')

def terminal(x, y, names, title, pitch=26, side='right'):
    """screw terminal block; returns pin coords. side = where wires leave the board"""
    h = pitch * len(names) + 10
    add(f'<rect x="{x - 14}" y="{y - 18}" width="28" height="{h}" rx="3" fill="#3b7dd8" stroke="#1f4e8c" stroke-width="1.4"/>')
    text(x, y - 24, title, 11, anchor='middle', weight='600')
    pts = []
    for i, n in enumerate(names):
        py = y + i * pitch
        add(f'<circle cx="{x}" cy="{py}" r="6" fill="#d9d9d9" stroke="#555"/>')
        add(f'<line x1="{x-4}" y1="{py}" x2="{x+4}" y2="{py}" stroke="#555" stroke-width="1.5"/>')
        text(x + 18, py - 7, n, 10, color='#333', weight='600')
        pts.append((x, py))
    return pts

def gnd(x, y):
    """ground symbol hanging below (x, y)"""
    add(f'<line x1="{x}" y1="{y}" x2="{x}" y2="{y+8}" stroke="#222" stroke-width="2"/>')
    for i, w in enumerate((10, 6, 2.5)):
        yy = y + 8 + i * 4
        add(f'<line x1="{x-w}" y1="{yy}" x2="{x+w}" y2="{yy}" stroke="#222" stroke-width="2"/>')

# ---------------------------------------------------------------- canvas
add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
    'font-family="DejaVu Sans, Segoe UI, Helvetica, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="white"/>')
text(30, 40, 'BathFan — connection diagram', 22, weight='700')
text(30, 62, 'Physical wiring between modules. Component-level detail: see docs/schematic.svg', 13, color='#666')

# ---------------------------------------------------------------- PSU
box(30, 330, 120, 110, '12 V / 5 A', 'PSU SN-12D500\n(desktop brick)', fill='#eeeeee', tsize=14)
wire([(30, 385), (6, 385)], '#777', 4)
text(2, 405, '230 V', 10, color='#777')

# ---------------------------------------------------------------- board
BX, BY, BW, BH = 250, 90, 860, 680
box(BX, BY, BW, BH, '', fill='#eaf5ea', stroke='#4a8a4a', rx=12)
text(BX + 16, BY + 26, 'Controller board — perfboard 70×100 mm', 15, weight='700', color='#2e6b2e')
gnd(BX + 24, BY + 36); text(BX + 40, BY + 50, '= common GND (all grounds are joined)', 11, color='#2e6b2e')

# J1 DC in + F1
j1 = terminal(275, 370, ['+12V', 'GND'], 'J1 DC in')
wire([(150, 372), (168, 372)], C['12V'], 4); wire([(224, 372), (240, 372), (240, j1[0][1]), j1[0]], C['12V'], 4)
box(168, 358, 56, 28, '', fill='white', rx=4); text(196, 377, 'F1 5A', 11, anchor='middle', weight='600'); text(196, 350, 'inline fuse', 9, anchor='middle', color='#666')
wire([(150, 398), (232, 398), (232, j1[1][1]), j1[1]], C['GND'], 4)
text(228, 364, 'red', 10, color=C['12V']); text(152, 414, 'black', 10)
wire([j1[0], (380, 370)], C['12V'], 4)
wire([j1[1], (300, j1[1][1]), (300, 420)], C['GND'], 4); gnd(300, 420)

# +12 V rail
R12 = 150
wire([(380, 370), (400, 370), (400, R12), (1000, R12)], C['12V'], 4, '+12V rail', 3, (-70, -8))

# U2 buck
box(420, 190, 140, 100, 'U2  5 V buck', '7805-pinout module', fill='white')
pin(420, 255, 'IN'); pin(490, 290, 'GND'); pin(560, 255, 'OUT', 'right')
wire([(420, 255), (400, 255)], C['12V'], 3.2); dot(400, 255, C['12V'])
wire([(490, 290), (490, 305)], C['GND']); gnd(490, 305)
dot(400, 300, C['12V']); wire([(400, 300), (370, 300), (370, 306)], C['12V'], 2.4)
add('<rect x="360" y="306" width="20" height="14" rx="3" fill="#1f4e8c"/>')
text(355, 318, 'C1 100µF', 10, anchor='end', weight='600')
wire([(370, 320), (370, 326)], C['GND'], 2.4); gnd(370, 326)
wire([(560, 255), (580, 255), (580, 400), (UX := 600, 400)], C['5V'], 3.2, '+5V', 1, (6, 70))

# U1 D1 mini
UY = 340
box(UX, UY, 150, 260, 'U1  NodeMCU', 'v1.0 · ESP-12E', fill='#1f1f1f', stroke='#000')
add(f'<rect x="{UX+35}" y="{UY+215}" width="80" height="32" rx="3" fill="#bbb"/>')
text(UX + 75, UY + 236, 'micro-USB', 11, anchor='middle')
for n, y in [('VIN', 400), ('GND', 430), ('3V3', 460)]:
    add(f'<circle cx="{UX}" cy="{y}" r="4.5" fill="#d4af37" stroke="#7a6212"/>')
    text(UX + 10, y + 4, n, 11, color='white')
for n, y in [('D7', 395), ('D6', 425), ('D5', 455), ('D1', 500), ('D2', 530)]:
    add(f'<circle cx="{UX+150}" cy="{y}" r="4.5" fill="#d4af37" stroke="#7a6212"/>')
    text(UX + 140, y + 4, n, 11, anchor='end', color='white')
RX = UX + 150
wire([(UX, 430), (570, 430)], C['GND']); gnd(570, 430)

BLX, BLW = 830, 170
# Fan power switch  <- D7
box(BLX, 175, BLW, 110, 'Fan power switch', 'Q1 FQP27P06 + heatsink\nQ2 BC547\nR1 R2 R3, D1 1N5822', fill='white', tsize=13)
wire([(860, R12), (860, 175)], C['12V'], 3.2); dot(860, R12, C['12V'])
wire([(RX, 395), (790, 395), (790, 240), (BLX, 240)], C['EN'])
text(RX + 6, 389, 'FAN_EN', 10, color=C['EN'], weight='600')
wire([(915, 285), (915, 300)], C['GND']); gnd(915, 300)

# Tach pull-up  <- D6
box(BLX, 330, BLW, 50, 'R6 10k pull-up', '', fill='white', tsize=12)
wire([(RX, 425), (805, 425), (805, 360), (BLX, 360)], C['TACH'])
text(RX + 6, 419, 'TACH', 10, color=C['TACH'], weight='600')
wire([(975, 330), (975, 312)], C['3V3']); text(982, 316, '3V3', 10, color=C['3V3'], weight='600')

# PWM driver  <- D5
box(BLX, 430, BLW, 80, 'PWM driver', 'Q3 BS170\nR4 100Ω, R5 100k', fill='white', tsize=13)
wire([(RX, 455), (815, 455), (815, 470), (BLX, 470)], C['PWM'])
text(RX + 6, 449, 'PWM', 10, color=C['PWM'], weight='600')
wire([(915, 510), (915, 525)], C['GND']); gnd(915, 525)

# ---------------------------------------------------------------- board-edge terminals
TX = 1070
J2A = terminal(TX, 215, ['+12V', 'GND'], 'J2a 5 mm')
J2B = terminal(TX, 380, ['TACH', 'PWM'], 'J2b 2.54')
J3 = terminal(TX, 600, ['SCL', 'SDA', 'n/c', '3V3', 'GND'], 'J3 sensor')

wire([(BLX + BLW, 215), J2A[0]], C['12V'], 4)
text(BLX + BLW + 6, 208, 'FAN+12V', 10, color=C['12V'], weight='600')
wire([J2A[1], (1040, J2A[1][1]), (1040, 262)], C['GND'], 4); gnd(1040, 262)
wire([(BLX + BLW, 360), (1030, 360), (1030, J2B[0][1]), J2B[0]], C['TACH'])
wire([(BLX + BLW, 470), (1040, 470), (1040, J2B[1][1]), J2B[1]], C['PWM'])
wire([(RX, 500), (770, 500), (770, J3[0][1]), J3[0]], C['SCL'])
text(RX + 6, 494, 'SCL', 10, color=C['SCL'], weight='600')
wire([(RX, 530), (760, 530), (760, J3[1][1]), J3[1]], C['SDA'])
text(RX + 6, 524, 'SDA', 10, color=C['SDA'], weight='600')
wire([J3[4], (1050, J3[4][1]), (1050, 712)], C['GND']); gnd(1050, 712)
wire([(UX, 460), (555, 460), (555, 740), (1030, 740), (1030, J3[3][1]), J3[3]], C['3V3'], 3.2, '3V3', 2, (10, -8))

# ---------------------------------------------------------------- fan
FX, FY = 1300, 110
box(FX, FY, 240, 240, '', fill='#2a2a2a', stroke='#000', rx=14)
add(f'<circle cx="{FX+120}" cy="{FY+120}" r="100" fill="#3a3a3a" stroke="#111" stroke-width="2"/>')
add(f'<circle cx="{FX+120}" cy="{FY+120}" r="38" fill="#cfcfcf" stroke="#111"/>')
text(FX + 120, FY + 116, 'Delta', 11, anchor='middle', weight='600')
text(FX + 120, FY + 131, 'PFC1212DE', 10, anchor='middle')
text(FX + 120, FY + 268, 'Fan 12 V 3.24 A, 4-wire PWM', 13, anchor='middle', weight='600')
fan = [('red', C['12V'], J2A[0], 190, 4), ('black', C['GND'], J2A[1], 215, 4),
       ('blue / yellow *', C['TACH'], J2B[0], 245, 3.2), ('yellow / blue *', C['PWM'], J2B[1], 270, 3.2)]
for i, (lbl, col, (px, py), fy, w) in enumerate(fan):
    vx = 1150 + i * 10
    wire([(px, py), (vx, py), (vx, fy), (FX, fy)], col, w)
    text(1195, fy - 6, lbl, 11, color=col, weight='600')

# ---------------------------------------------------------------- sensor
SX, SY = 1330, 570
box(SX, SY, 190, 120, 'Humidity sensor', 'SHT40 breakout or\nSHT30/31 probe · I²C 0x44', fill='white')
text(SX + 95, SY + 140, 'mount high, out of direct spray', 11, anchor='middle', color='#666')
for i, (n, col, j) in enumerate([('SCL', C['SCL'], 0), ('SDA', C['SDA'], 1), ('VCC', C['3V3'], 3), ('GND', C['GND'], 4)]):
    px, py = J3[j]
    sy = SY + 30 + i * 22
    vx = 1180 + i * 10
    wire([(px, py), (vx, py), (vx, sy), (SX, sy)], col)
    text(SX - 8, sy - 5, n, 11, anchor='end', color=col, weight='600')
text(1150, 730, '4-core cable to the sensor, up to ~2 m', 11, color='#666')

# ---------------------------------------------------------------- legend & notes
LY = 815
items = [('+12V', C['12V']), ('GND', C['GND']), ('+5V', C['5V']), ('3V3', C['3V3']), ('FAN_EN', C['EN']),
         ('PWM', C['PWM']), ('TACH', C['TACH']), ('SDA', C['SDA']), ('SCL', C['SCL'])]
x = 30
text(x, LY - 2, 'Wires:', 12, weight='700'); x += 60
for n, col in items:
    add(f'<line x1="{x}" y1="{LY-6}" x2="{x+28}" y2="{LY-6}" stroke="{col}" stroke-width="4" stroke-linecap="round"/>')
    text(x + 34, LY - 2, n, 12); x += 34 + 10 * len(n) + 26
text(30, LY + 26, '* Delta swaps blue/yellow between models: ground each briefly with the fan running — the one that slows the fan is PWM.  '
     'Thick lines carry fan current (3–4 A): use 0.75 mm² wire.', 12, color='#444')
text(30, LY + 46, 'Keep the PSU, board and fuse outside the bathroom wet zones; only the fan and the sensor cable enter the room.', 12, color='#444')
add('</svg>')

open(sys.argv[1], 'w').write('\n'.join(out))
