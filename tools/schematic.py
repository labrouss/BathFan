"""BathFan schematic — generates docs/schematic.svg with schemdraw.
Usage: pip install schemdraw && python tools/schematic.py docs/schematic.svg
Blocks are connected by net labels (tags), like a normal multi-block schematic."""
import sys
import schemdraw
import schemdraw.elements as elm

out = sys.argv[1]
schemdraw.svgconfig.text = 'text'

def net(d, at, name, direction='right'):
    """Net label (flag) at a point."""
    t = elm.Tag(width=0.22*len(name)+0.5).at(at).label(name, loc='center', fontsize=9)
    getattr(t, direction)()
    d += t
    return t

with schemdraw.Drawing(file=out, show=False) as d:
    d.config(fontsize=11, unit=2.0, lw=1.3, bgcolor='white')

    # ======================================================================
    # Block 1 — Power input & 5 V buck  (top-left)
    # ======================================================================
    d += elm.Label().at((0, 3.2)).label('POWER', fontsize=13, halign='left')
    j1 = elm.Header(rows=2, pinsleft=['+12V', 'GND'], shownumber=False, pinspacing=1.0).at((0.6, 0)).anchor('pin1').label('J1  DC jack 5.5×2.1\n12 V / 5 A PSU', loc='top', fontsize=9)
    d += j1
    d += elm.Line().at(j1.pin1).right(0.8)
    d += elm.Fuse().right(2.4).label('F1\n5 A', fontsize=9)
    d += (p12 := elm.Dot())
    d += elm.Line().right(1.2)
    d += elm.Vdd().label('+12V')
    d += elm.Line().at(j1.pin2).right(0.8)
    d += elm.Ground()

    buck = elm.Ic(pins=[elm.IcPin(name='IN', side='left', slot='2/2'),
                        elm.IcPin(name='GND', side='bottom', slot='1/1'),
                        elm.IcPin(name='OUT', side='right', slot='2/2')],
                  size=(2.8, 2), pinspacing=1).label('U2  5 V buck, 7805-pinout (IN-GND-OUT)', loc='top', fontsize=9).at((9.5, -1.6)).anchor('IN')
    d += buck
    d += elm.Line().at(buck['IN']).left(1.4)
    d += (cin := elm.Dot())
    d += elm.Line().left(0.6)
    d += elm.Vdd().label('+12V')
    d += elm.Capacitor(polar=True).at(cin.center).down(1.6).label('C1\n100µF', loc='bottom', fontsize=9)
    d += elm.Ground()
    d += elm.Line().at(buck['GND']).down(0.4)
    d += elm.Ground()
    d += elm.Line().at(buck['OUT']).right(1.6)
    d += elm.Vdd().label('+5V')

    # ======================================================================
    # Block 2 — MCU  (top-right)
    # ======================================================================
    d += elm.Label().at((18, 3.6)).label('CONTROLLER', fontsize=13, halign='left')
    mcu = elm.Ic(pins=[
            elm.IcPin(name='VIN', side='left', slot='6/6'),
            elm.IcPin(name='3V3', side='left', slot='5/6'),
            elm.IcPin(name='GND', side='left', slot='4/6'),
            elm.IcPin(name='D7', pin='GPIO13', side='right', slot='6/6'),
            elm.IcPin(name='D6', pin='GPIO12', side='right', slot='5/6'),
            elm.IcPin(name='D5', pin='GPIO14', side='right', slot='4/6'),
            elm.IcPin(name='D2', pin='GPIO4', side='right', slot='2/6'),
            elm.IcPin(name='D1', pin='GPIO5', side='right', slot='1/6'),
        ], size=(3.4, 6.2), pinspacing=1.0).label('U1  NodeMCU v1.0 (ESP-12E)  ·  or D1 mini (VIN = 5V pin)', loc='bottom', fontsize=10).at((22.5, 2.5)).anchor('VIN')
    d += mcu
    d += elm.Line().at(mcu['VIN']).left(0.8)
    d += elm.Vdd().label('+5V')
    d += elm.Line().at(mcu['3V3']).left(1.6)
    d += elm.Vdd().label('3V3')
    d += elm.Line().at(mcu['GND']).left(0.8)
    d += elm.Ground()
    for pin, name in [('D7', 'FAN_EN'), ('D6', 'FAN_TACH'), ('D5', 'FAN_PWM'), ('D2', 'SDA'), ('D1', 'SCL')]:
        d += elm.Line().at(mcu[pin]).right(0.6)
        net(d, d.here, name, 'right')

    # ======================================================================
    # Block 3 — High-side fan power switch  (bottom-left)
    # ======================================================================
    y0 = -7.0
    d += elm.Label().at((0, y0 + 1.6)).label('FAN POWER SWITCH (high side)', fontsize=13, halign='left')
    q1 = elm.PFet(bulk=True).theta(0).reverse().at((6, y0 - 1.4)).anchor('source') \
        .label('Q1  FQP27P06\n+ TO-220 heatsink', loc='right', ofst=(0.9, 0), fontsize=9)
    d += q1
    S, D, G = q1.absanchors['source'], q1.absanchors['drain'], q1.absanchors['gate']
    d += elm.Line().at(S).up(1.4)
    d += (rail := elm.Dot())
    d += elm.Vdd().at(rail.center).label('+12V')
    d += elm.Line().at(rail.center).left(3.0)
    d += elm.Resistor().down(S[1] + 1.4 - G[1]).label('R1\n10k', loc='bottom', fontsize=9)
    d += (g := elm.Dot())
    d += elm.Line().at(g.center).to(G)
    d += elm.Line().at(g.center).down(1.0)
    q2 = elm.BjtNpn(circle=True).theta(0).at(d.here).anchor('collector').label('Q2\nBC547', loc='right', ofst=(0.2, 0), fontsize=9)
    d += q2
    d += elm.Ground().at(q2.absanchors['emitter'])
    d += elm.Line().at(q2.absanchors['base']).left(0.8)
    d += (b := elm.Dot())
    d += elm.Resistor().left(2.4).label('R2  1k', fontsize=9)
    d += elm.Tag(width=2.0).left().label('FAN_EN', loc='center', fontsize=9)
    d += elm.Resistor().at(b.center).down(1.8).label('R3\n10k', loc='bottom', fontsize=9)
    d += elm.Ground()
    d += elm.Line().at(D).down(1.2)
    d += (fp := elm.Dot())
    d += elm.Line().right(3.2)
    d += elm.Tag(width=2.4).right().label('FAN+12V', loc='center', fontsize=9)
    d += elm.Schottky().at(fp.center).down(2.0).reverse().label('D1\n1N5822', loc='bottom', fontsize=9)
    d += elm.Ground()

    # ======================================================================
    # Block 4 — PWM level shifter & tach  (bottom-middle)
    # ======================================================================
    x4 = 15.5
    d += elm.Label().at((x4, y0 + 1.6)).label('PWM DRIVE + TACH', fontsize=13, halign='left')
    P = (x4 + 2.2, y0 - 2.2)
    d += elm.Tag(width=2.2).at(P).left().label('FAN_PWM', loc='center', fontsize=9)
    d += elm.Resistor().at(P).right(2.0).label('R4  100Ω', fontsize=9)
    d += (gp := elm.Dot())
    q3 = elm.NFet().theta(0).reverse().at(gp.center).anchor('gate') \
        .label('Q3  BS170\n(pinout D-G-S)', loc='right', ofst=(0.4, 0), fontsize=9)
    d += q3
    d += elm.Ground().at(q3.absanchors['source'])
    d += elm.Line().at(q3.absanchors['drain']).up(0.9)
    d += elm.Line().right(1.6)
    d += elm.Tag(width=3.0).right().label('FAN_PWM_OUT', loc='center', fontsize=9)
    d += elm.Resistor().at(gp.center).down(2.0).label('R5\n100k', loc='bottom', fontsize=9)
    d += elm.Ground()

    T = (x4 + 2.2, y0 - 6.8)
    d += elm.Vdd().at(T).label('3V3')
    d += elm.Resistor().at(T).down(2.0).label('R6  10k (tach pull-up)', loc='bottom', fontsize=9)
    d += (td := elm.Dot())
    d += elm.Line().left(0.6)
    d += elm.Tag(width=2.4).left().label('FAN_TACH', loc='center', fontsize=9)

    # ======================================================================
    # Block 5 — Fan & sensor connectors  (bottom-right)
    # ======================================================================
    x5 = 29.5
    d += elm.Label().at((x5 - 4, y0 + 1.6)).label('FAN + SENSOR CONNECTORS', fontsize=13, halign='left')
    j2 = elm.Header(rows=4, pinsright=['+12V  red', 'GND  black', 'TACH  *', 'PWM  *'], shownumber=True, pinspacing=1.0) \
        .at((x5, y0 - 1.0)).anchor('pin1').label('J2  Fan — Delta PFC1212DE', loc='top', fontsize=9)
    d += j2
    for pin, name, w in [('pin1', 'FAN+12V', 2.4), ('pin3', 'FAN_TACH', 2.4), ('pin4', 'FAN_PWM_OUT', 3.0)]:
        d += elm.Line().at(j2.absanchors[pin]).left(0.6)
        d += elm.Tag(width=w).left().label(name, loc='center', fontsize=9)
    d += elm.Line().at(j2.absanchors['pin2']).left(0.6)
    d += elm.Tag(width=1.4).left().label('GND', loc='center', fontsize=9)

    j3 = elm.Header(rows=4, pinsright=['3V3 (J3-4)', 'GND (J3-5)', 'SDA (J3-2)', 'SCL (J3-1)'], shownumber=True, pinspacing=1.0) \
        .at((x5, y0 - 7.0)).anchor('pin1').label('J3  Sensor — SHT40 / SHT3x (I²C 0x44)', loc='top', fontsize=9)
    d += j3
    for pin, name in [('pin1', '3V3'), ('pin2', 'GND')]:
        d += elm.Line().at(j3.absanchors[pin]).left(0.6)
        d += elm.Tag(width=1.4).left().label(name, loc='center', fontsize=9)
    for pin, name in [('pin3', 'SDA'), ('pin4', 'SCL')]:
        d += elm.Line().at(j3.absanchors[pin]).left(0.6)
        d += elm.Tag(width=1.4).left().label(name, loc='center', fontsize=9)

    # Notes
    d += elm.Label().at((0, y0 - 12.0)).label(
        'Notes:  * Delta swaps blue/yellow between models — ground each briefly with the fan running; the one that slows the fan is PWM.\n'
        '            All GNDs common (PSU, buck, D1 mini, sensor, fan).  FAN_EN HIGH → Q2 on → Q1 gate pulled low → fan powered.\n'
        '            Q3 inverts PWM (firmware FAN_PWM_INVERT=1); the fan\'s internal 5 V pull-up never reaches the ESP8266.',
        fontsize=9, halign='left')
