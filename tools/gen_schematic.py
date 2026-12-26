# Generates the PocketTape schematic in KiCad 5 (legacy) format, for EasyEDA Standard,
# plus a KiCad 6+ file used for verification and for the PDF.
# Usage: python3 tools/gen_schematic.py hardware/kicad hardware/kicad/pockettape.kicad_sch
import sys, os
OUT = sys.argv[1]
NAME = "pockettape"

# ---------------------------------------------------------------- library
syms = {}
def sym(name, ref, body, pins, fields=(0, 0, 0, 0), extra=""):
    syms[name] = dict(ref=ref, body=body, pins=pins, fields=fields, extra=extra)

def box_ic(name, ref, left, right, w=800, pitch=100, top_pins=(), bottom_pins=()):
    # left/right: list of (name, number, type); pins 200 mil long
    n = max(len(left), len(right))
    h = n * pitch + 100
    y0 = (n - 1) * pitch // 2
    pins = []
    for i, (pn, num, t) in enumerate(left):
        pins.append((pn, num, -w // 2 - 200, y0 - i * pitch, 200, 'R', t))
    for i, (pn, num, t) in enumerate(right):
        pins.append((pn, num, w // 2 + 200, y0 - i * pitch, 200, 'L', t))
    body = "S %d %d %d %d 0 1 10 f" % (-w // 2, h // 2, w // 2, -h // 2)
    sym(name, ref, body, pins, fields=(0, h // 2 + 100, 0, -h // 2 - 100))

# ESP32-C3 Super Mini (physical pin order)
box_ic("ESP32-C3_SuperMini", "U",
       left=[("IO5", 1, 'B'), ("IO6", 2, 'B'), ("IO7", 3, 'B'), ("IO8", 4, 'B'),
             ("IO9", 5, 'B'), ("IO10", 6, 'B'), ("IO20", 7, 'B'), ("IO21", 8, 'B')],
       right=[("5V", 16, 'W'), ("GND", 15, 'W'), ("3V3", 14, 'w'), ("IO4", 13, 'B'),
              ("IO3", 12, 'B'), ("IO2", 11, 'B'), ("IO1", 10, 'B'), ("IO0", 9, 'B')], w=900)
box_ic("SD_Module", "J", left=[("GND", 1, 'W'), ("+5V", 2, 'W'), ("CS", 3, 'I'), ("MOSI", 4, 'I'),
                               ("SCK", 5, 'I'), ("MISO", 6, 'O')], right=[], w=600)
box_ic("Nokia5110_LCD", "J", left=[("VCC", 1, 'W'), ("GND", 2, 'W'), ("SCE", 3, 'I'), ("RST", 4, 'I'),
                                   ("D/C", 5, 'I'), ("DN", 6, 'I'), ("SCLK", 7, 'I'), ("LED", 8, 'P')],
       right=[], w=700)
box_ic("Joystick_KY-023", "J", left=[("GND", 1, 'W'), ("+5V", 2, 'W'), ("VRx", 3, 'O'), ("VRy", 4, 'O'),
                                     ("SW", 5, 'O')], right=[], w=700)
box_ic("Tape_Connector_4p", "J", left=[("GND", 1, 'P'), ("IN", 2, 'P'), ("OUT", 3, 'P'), ("VCC", 4, 'P')],
       right=[], w=500)
box_ic("Sharp_11pin", "J", left=[("NC", 1, 'N'), ("VCC", 2, 'P'), ("GND", 3, 'P'), ("NC", 4, 'N'),
                                 ("NC", 5, 'N'), ("XIN", 6, 'P'), ("MT_OUT", 7, 'P'), ("NC", 8, 'N'),
                                 ("NC", 9, 'N'), ("NC", 10, 'N'), ("NC", 11, 'N')], right=[], w=700)
box_ic("TI74_DockBus_10pin", "J", left=[("PO_+6V", 1, 'P'), ("PI", 2, 'P'), ("D0", 3, 'P'), ("D1", 4, 'P'),
                                        ("D2", 5, 'P'), ("D3", 6, 'P'), ("HSK", 7, 'P'), ("BAV", 8, 'P'),
                                        ("RESET", 9, 'P'), ("GND", 10, 'P')], right=[], w=700)
# Vertical resistor
sym("R", "R", "S -40 100 40 -100 0 1 10 N",
    [("~", 1, 0, 150, 50, 'D', 'P'), ("~", 2, 0, -150, 50, 'U', 'P')], fields=(80, 0, -80, 0))
# Horizontal diode: cathode (1) on the left, anode (2) on the right
sym("D", "D", "P 2 0 1 10 -50 50 -50 -50 N\nP 4 0 1 10 50 50 50 -50 -50 0 50 50 N",
    [("K", 1, -150, 0, 100, 'R', 'P'), ("A", 2, 150, 0, 100, 'L', 'P')], fields=(0, 100, 0, -100))
# NPN, pins 1=C 2=B 3=E (TO-92 BC337: C B E)
sym("Q_NPN_CBE", "Q",
    "C 50 0 111 0 1 10 N\nP 2 0 1 15 0 75 0 -75 N\nP 2 0 1 10 0 25 100 100 N\n"
    "P 2 0 1 10 0 -25 100 -100 N\nP 4 0 1 10 90 -70 70 -90 50 -50 90 -70 F",
    [("C", 1, 100, 200, 100, 'D', 'P'), ("B", 2, -200, 0, 200, 'R', 'I'), ("E", 3, 100, -200, 100, 'U', 'P')],
    fields=(250, 50, 250, -50))

def lib_text():
    L = ["EESchema-LIBRARY Version 2.4", "#encoding utf-8"]
    for n, s in syms.items():
        f = s["fields"]
        L += ["#", "# " + n, "#",
              "DEF %s %s 0 40 Y Y 1 F N" % (n, s["ref"]),
              'F0 "%s" %d %d 50 H V C CNN' % (s["ref"], f[0], f[1]),
              'F1 "%s" %d %d 50 H V C CNN' % (n, f[2], f[3]),
              'F2 "" 0 0 50 H I C CNN', 'F3 "" 0 0 50 H I C CNN', "DRAW"]
        L += s["body"].split("\n")
        for (pn, num, x, y, ln, o, t) in s["pins"]:
            L.append("X %s %d %d %d %d %s 50 50 1 1 %s" % (pn.replace(" ", "_"), num, x, y, ln, o, t))
        L += ["ENDDRAW", "ENDDEF"]
    L += ["#", "#End Library", ""]
    return "\n".join(L)

# ---------------------------------------------------------------- schematic
items = []
placements = []
notes = []
ts = [0x5F000000]
def comp(libname, ref, value, x, y, nets, note=None):
    """nets: dict pin_number -> net name (None = not connected)"""
    ts[0] += 1
    s = syms[libname]
    placements.append((libname, ref, value, x, y, nets))
    f = s["fields"]
    items.append("$Comp\nL %s %s\nU 1 1 %08X\nP %d %d\n"
                 'F 0 "%s" H %d %d 50  0000 C CNN\n'
                 'F 1 "%s" H %d %d 50  0000 C CNN\n'
                 'F 2 "" H %d %d 50  0001 C CNN\n'
                 'F 3 "" H %d %d 50  0001 C CNN\n'
                 "\t1    %d %d\n\t1    0    0    -1  \n$EndComp"
                 % (libname, ref, ts[0], x, y, ref, x + f[0], y - f[1], value, x + f[2], y - f[3],
                    x, y, x, y, x, y))
    for (pn, num, px, py, ln, o, t) in s["pins"]:
        ax, ay = x + px, y - py
        net = nets.get(num)
        if net is None:
            items.append("NoConn ~ %d %d" % (ax, ay))
            continue
        d = {'R': (-1, 0), 'L': (1, 0), 'U': (0, 1), 'D': (0, -1)}[o]
        L = 300
        bx, by = ax + d[0] * L, ay + d[1] * L
        items.append("Wire Wire Line\n\t%d %d %d %d" % (ax, ay, bx, by))
        orient = {(-1, 0): 2, (1, 0): 0, (0, 1): 3, (0, -1): 1}[d]
        items.append("Text Label %d %d %d    50   ~ 0\n%s" % (bx, by, orient, net))

def note(x, y, text, size=60):
    notes.append((x, y, text, size))
    items.append("Text Notes %d %d 0    %d   ~ 0\n%s" % (x, y, size, text))

# --- ESP32
comp("ESP32-C3_SuperMini", "U1", "ESP32-C3 Super Mini", 3000, 2600, {
    1: "SD_MISO", 2: "MOSI", 3: "SD_CS", 4: None, 5: "LCD_RST", 6: "TAPE_OUT_DRV", 7: "LCD_SCE", 8: "LCD_DC",
    16: "+5V", 15: "GND", 14: "+3V3", 13: "SCK", 12: "TAPE_IN", 11: "JOY_SW", 10: "JOY_X", 9: "JOY_Y"})
note(2200, 1750, "ESP32-C3 Super Mini - powered from USB, NEVER from the pocket computer")
note(2200, 3400, "IO8 = blue LED on the module (no external connection)", 50)
# --- SD
comp("SD_Module", "J1", "microSD reader (SPI)", 6000, 1700, {
    1: "GND", 2: "+5V", 3: "SD_CS", 4: "MOSI", 5: "SCK", 6: "SD_MISO"})
note(5300, 1050, "SD reader (alternatively: module +3.3 to +3V3, +5 not connected)", 50)
# --- Display
comp("Nokia5110_LCD", "J2", "Nokia 5110 (PCD8544)", 6000, 3300, {
    1: "+3V3", 2: "GND", 3: "LCD_SCE", 4: "LCD_RST", 5: "LCD_DC", 6: "MOSI", 7: "SCK", 8: "LCD_LED"})
comp("R", "R1", "330", 7300, 3800, {1: "LCD_LED", 2: "+3V3"})
note(5300, 2550, "Nokia 5110 display: SCK and MOSI shared with the SD", 50)
# --- Joystick
comp("Joystick_KY-023", "J3", "Joystick PS2 (KY-023)", 6000, 5000, {
    1: "GND", 2: "+3V3", 3: "JOY_X", 4: "JOY_Y", 5: "JOY_SW"})
note(5300, 4450, "Joystick: powered from 3V3, NOT 5V", 50)
# --- Tape interface board
note(1500, 5500, "TAPE INTERFACE BOARD (shared by Sharp and TI-74)", 70)
comp("R", "R2", "33k", 1900, 6200, {1: "+3V3", 2: "TAPE_IN"})
comp("D", "D1", "1N4148 / BAT42", 2800, 6800, {1: "TAPE_IN_LINE", 2: "TAPE_IN"})
note(1500, 7200, "Input: diode with cathode towards the cable; 33k pull-up (10k with a Schottky)", 50)
comp("R", "R3", "2k2", 1900, 8200, {1: "TAPE_OUT_DRV", 2: "Q1_B"})
comp("R", "R4", "270k", 2700, 8900, {1: "Q1_B", 2: "GND"})
comp("Q_NPN_CBE", "Q1", "BC337", 3700, 8400, {1: "TAPE_OUT_LINE", 2: "Q1_B", 3: "GND"})
comp("R", "R5", "10k", 4700, 7900, {1: "POCKET_VCC", 2: "TAPE_OUT_LINE"})
note(1500, 9700, "Output: NPN open collector, 10k pull-up to the pocket Vcc (TAPE_OUT_INVERTED 1)", 50)
comp("Tape_Connector_4p", "J4", "Tape board connector", 6300, 7700, {
    1: "GND", 2: "TAPE_IN_LINE", 3: "TAPE_OUT_LINE", 4: "POCKET_VCC"})
# --- Cables
note(8000, 5500, "CABLES (one at a time on connector J4)", 70)
comp("Sharp_11pin", "J5", "Sharp 11 pin (PC-1260/1261, PC-E500)", 9200, 6700, {
    1: None, 2: "POCKET_VCC", 3: "GND", 4: None, 5: None, 6: "TAPE_OUT_LINE", 7: "TAPE_IN_LINE",
    8: None, 9: None, 10: None, 11: None})
note(8300, 7650, "Sharp: pin 2 Vcc, 3 GND, 6 XIN, 7 MT OUT", 50)
comp("TI74_DockBus_10pin", "J6", "TI-74 DOCK-BUS", 12000, 6650, {
    1: None, 2: None, 3: "TAPE_OUT_LINE", 4: None, 5: None, 6: "TAPE_IN_LINE", 7: None, 8: None,
    9: None, 10: "GND"})
note(10800, 7600, "TI-74: pin 3 D0, 6 D3, 10 GND; J4 VCC not connected", 50)

sch = ["EESchema Schematic File Version 4", "EELAYER 30 0", "EELAYER END",
       "$Descr A3 16535 11693", "encoding utf-8", "Sheet 1 1", 'Title "PocketTape"',
       'Date "2026-11-22"', 'Rev "1"', 'Comp ""', 'Comment1 "Digital tape recorder for Sharp and TI-74 pocket computers"',
       'Comment2 ""', 'Comment3 ""', 'Comment4 ""', "$EndDescr"] + items + ["$EndSCHEMATC", ""]
os.makedirs(OUT, exist_ok=True)
open(os.path.join(OUT, NAME + ".sch"), "w").write("\n".join(sch))
lt = lib_text()
open(os.path.join(OUT, NAME + ".lib"), "w").write(lt)
open(os.path.join(OUT, NAME + "-cache.lib"), "w").write(lt)
open(os.path.join(OUT, NAME + ".pro"), "w").write("update=22/11/2026\nversion=1\n[eeschema]\nversion=1\nLibDir=\n[eeschema/libraries]\nLibName1=" + NAME + "\n")

# ---------------------------------------------------------------- KiCad 6+ (verification and PDF)
import uuid as _u
def U(): return str(_u.uuid4())
mm = lambda v: round(v * 0.0254, 4)
TYP = {'W': 'power_in', 'w': 'power_out', 'B': 'bidirectional', 'I': 'input', 'O': 'output',
       'P': 'passive', 'N': 'no_connect', 'U': 'unspecified'}
ANG = {'R': 0, 'L': 180, 'U': 90, 'D': 270}
eff = '(effects (font (size 1.27 1.27)))'
def gfx(body):
    out = []
    for line in body.split("\n"):
        t = line.split()
        if t[0] == 'S':
            x1, y1, x2, y2 = map(int, t[1:5]); fill = 'background' if t[-1] == 'f' else 'none'
            out.append('(rectangle (start %s %s) (end %s %s) (stroke (width 0.254) (type default)) (fill (type %s)))'
                       % (mm(x1), mm(y1), mm(x2), mm(y2), fill))
        elif t[0] == 'P':
            n = int(t[1]); pts = list(map(int, t[5:5 + 2 * n])); fill = 'outline' if t[-1] == 'F' else 'none'
            xy = ' '.join('(xy %s %s)' % (mm(pts[i]), mm(pts[i + 1])) for i in range(0, 2 * n, 2))
            out.append('(polyline (pts %s) (stroke (width 0.254) (type default)) (fill (type %s)))' % (xy, fill))
        elif t[0] == 'C':
            x, y, r = map(int, t[1:4])
            out.append('(circle (center %s %s) (radius %s) (stroke (width 0.254) (type default)) (fill (type none)))'
                       % (mm(x), mm(y), mm(r)))
    return ' '.join(out)
root = U()
o = ['(kicad_sch (version 20230121) (generator eeschema) (uuid %s) (paper "A3")' % root,
     '(title_block (title "PocketTape"))', '(lib_symbols']
for n, sd in syms.items():
    pins = ' '.join('(pin %s line (at %s %s %d) (length %s) (name "%s" %s) (number "%d" %s))'
                    % (TYP[t], mm(x), mm(y), ANG[o_], mm(ln), pn, eff, num, eff)
                    for (pn, num, x, y, ln, o_, t) in sd["pins"])
    o.append('(symbol "%s:%s" (in_bom yes) (on_board yes) (property "Reference" "%s" (at 0 0 0) %s) '
             '(property "Value" "%s" (at 0 0 0) %s) (symbol "%s_0_1" %s) (symbol "%s_1_1" %s))'
             % (NAME, n, sd["ref"], eff, n, eff, n, gfx(sd["body"]), n, pins))
o.append(')')
for (libname, ref, value, x, y, nets) in placements:
    sd = syms[libname]
    pins = ' '.join('(pin "%d" (uuid %s))' % (p[1], U()) for p in sd["pins"])
    o.append('(symbol (lib_id "%s:%s") (at %s %s 0) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid %s) '
             '(property "Reference" "%s" (at %s %s 0) %s) (property "Value" "%s" (at %s %s 0) %s) %s '
             '(instances (project "%s" (path "/%s" (reference "%s") (unit 1)))))'
             % (NAME, libname, mm(x), mm(y), U(), ref, mm(x + sd["fields"][0]), mm(y - sd["fields"][1]), eff,
                value, mm(x + sd["fields"][2]), mm(y - sd["fields"][3]), eff,
                pins, NAME, root, ref))
import re as _re
for it in items:
    if it.startswith("Wire"):
        a = list(map(int, it.split("\n")[1].split()))
        o.append('(wire (pts (xy %s %s) (xy %s %s)) (stroke (width 0) (type default)) (uuid %s))'
                 % (mm(a[0]), mm(a[1]), mm(a[2]), mm(a[3]), U()))
    elif it.startswith("Text Label"):
        h, net = it.split("\n"); t = h.split()
        o.append('(label "%s" (at %s %s %d) %s (uuid %s))'
                 % (net, mm(int(t[2])), mm(int(t[3])), {0: 0, 1: 90, 2: 180, 3: 270}[int(t[4])], eff, U()))
    elif it.startswith("NoConn"):
        t = it.split()
        o.append('(no_connect (at %s %s) (uuid %s))' % (mm(int(t[2])), mm(int(t[3])), U()))
for (x, y, text, size) in notes:
    o.append('(text "%s" (at %s %s 0) (effects (font (size 1.5 1.5)) (justify left bottom)) (uuid %s))'
             % (text.replace('"', "'"), mm(x), mm(y), U()))
o.append('(sheet_instances (path "/" (page "1"))))')
open(sys.argv[2], "w").write("\n".join(o))
print("ok")
