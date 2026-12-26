# Illustrated schematic of the tape interface board (input and output to the pocket computer) -> SVG
# Usage: python3 tools/gen_tape_schematic.py hardware/tape-interface/tape-interface.svg
import sys
OUT = sys.argv[1]
W, H = 1500, 1000
o = []
def add(s): o.append(s)
def line(x1, y1, x2, y2, c="#1a7f37", w=2.5): add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{c}" stroke-width="{w}" stroke-linecap="round"/>')
def poly(pts, c="#1a7f37", w=2.5): add('<polyline points="%s" fill="none" stroke="%s" stroke-width="%s" stroke-linejoin="round"/>' % (" ".join(f"{x},{y}" for x, y in pts), c, w))
def text(x, y, s, size=14, anchor="start", c="#222", bold=False, italic=False):
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" fill="{c}"' + (' font-weight="bold"' if bold else '') + (' font-style="italic"' if italic else '') + f'>{s}</text>')
def dot(x, y): add(f'<circle cx="{x}" cy="{y}" r="5" fill="#1a7f37"/>')
def gnd(x, y):
    line(x, y, x, y + 14); line(x - 14, y + 14, x + 14, y + 14, "#222"); line(x - 9, y + 20, x + 9, y + 20, "#222"); line(x - 4, y + 26, x + 4, y + 26, "#222")
def res_v(x, y1, y2, name, val):
    m = (y1 + y2) / 2
    line(x, y1, x, m - 22); line(x, m + 22, x, y2)
    add(f'<rect x="{x-9}" y="{m-22}" width="18" height="44" fill="#fff" stroke="#8b0000" stroke-width="2.5"/>')
    text(x + 16, m - 3, name, 15, bold=True, c="#8b0000"); text(x + 16, m + 15, val, 14, c="#8b0000")
def res_h(x1, x2, y, name, val):
    m = (x1 + x2) / 2
    line(x1, y, m - 22, y); line(m + 22, y, x2, y)
    add(f'<rect x="{m-22}" y="{y-9}" width="44" height="18" fill="#fff" stroke="#8b0000" stroke-width="2.5"/>')
    text(m, y - 16, name, 15, "middle", "#8b0000", True); text(m, y + 30, val, 14, "middle", "#8b0000")
def diode(x1, x2, y):   # anode on the left, cathode on the right
    m = (x1 + x2) / 2
    line(x1, y, m - 14, y); line(m + 14, y, x2, y)
    add(f'<polygon points="{m-14},{y-14} {m-14},{y+14} {m+14},{y}" fill="#fff" stroke="#8b0000" stroke-width="2.5"/>')
    line(m + 14, y - 14, m + 14, y + 14, "#8b0000", 3)
def npn(cx, cy):
    add(f'<circle cx="{cx}" cy="{cy}" r="32" fill="#fff" stroke="#8b0000" stroke-width="2.5"/>')
    line(cx - 12, cy - 18, cx - 12, cy + 18, "#8b0000", 3.5)
    line(cx - 44, cy, cx - 12, cy, "#8b0000")
    line(cx - 12, cy - 8, cx + 14, cy - 26, "#8b0000"); line(cx + 14, cy - 26, cx + 14, cy - 44, "#8b0000")
    line(cx - 12, cy + 8, cx + 14, cy + 26, "#8b0000"); line(cx + 14, cy + 26, cx + 14, cy + 44, "#8b0000")
    add(f'<polygon points="{cx+14},{cy+26} {cx+1},{cy+24} {cx+7},{cy+14}" fill="#8b0000"/>')

add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Arial, Helvetica, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#fff"/>')
text(30, 40, "PocketTape – tape interface board (input from and output to the pocket computer)", 24, bold=True)
text(30, 66, "One board for Sharp and TI-74; the cable (Sharp 11-pin or TI-74 DOCK-BUS) plugs into J4, one at a time. GPIO pins from config.h.", 14, c="#555")

mx1, mx2, top = 120, 330, 140
add(f'<rect x="{mx1}" y="{top}" width="{mx2-mx1}" height="470" rx="12" fill="#1f3b73"/>')
add(f'<rect x="{(mx1+mx2)/2-40}" y="{top-26}" width="80" height="40" rx="6" fill="#bbb" stroke="#666"/>')
text((mx1 + mx2) / 2, top - 1, "USB", 13, "middle", "#222", True)
text((mx1 + mx2) / 2, top + 250, "ESP32-C3", 17, "middle", "#fff", True)
text((mx1 + mx2) / 2, top + 272, "Super Mini", 14, "middle", "#fff")
text((mx1 + mx2) / 2, top + 455, "antenna", 11, "middle", "#9fb3d9")
left = ["GPIO5", "GPIO6", "GPIO7", "GPIO8", "GPIO9", "GPIO10", "GPIO20", "GPIO21"]
right = ["5V", "G (GND)", "3V3", "GPIO4", "GPIO3", "GPIO2", "GPIO1", "GPIO0"]
used = {"GPIO10", "G (GND)", "3V3", "GPIO3"}
py = {}
for i, n in enumerate(left):
    y = top + 45 + i * 52; on = n in used
    add(f'<circle cx="{mx1+14}" cy="{y}" r="7" fill="{"#e6c35c" if on else "#7f8fb0"}" stroke="#333"/>')
    text(mx1 + 28, y + 5, n.replace("GPIO", "GP"), 13 if on else 12, c="#fff" if on else "#aab5cc", bold=on)
    py[n] = (mx1, y)
for i, n in enumerate(right):
    y = top + 45 + i * 52; on = n in used
    add(f'<circle cx="{mx2-14}" cy="{y}" r="7" fill="{"#e6c35c" if on else "#7f8fb0"}" stroke="#333"/>')
    text(mx2 - 28, y + 5, n.replace("GPIO", "GP").replace(" (GND)", ""), 13 if on else 12, "end", "#fff" if on else "#aab5cc", on)
    py[n] = (mx2, y)

x3, y3 = py["3V3"]; xg, yg = py["G (GND)"]
line(x3 - 7, y3, 400, y3); poly([(400, y3), (400, 110), (560, 110)])
text(410, 104, "+3V3", 15, c="#c0392b", bold=True)
line(xg - 7, yg, 370, yg); gnd(370, yg)

xi, yi = py["GPIO3"]
NODE_IN_X = 560
res_v(NODE_IN_X, 110, yi, "R2", "33 kΩ  (10 kΩ with a Schottky)")
line(xi - 7, yi, NODE_IN_X, yi); dot(NODE_IN_X, yi)
text(345, yi - 10, "GPIO3 = IN", 14, c="#1a7f37", bold=True)
diode(NODE_IN_X, 760, yi)
text(660, yi - 24, "D1  1N4148 / BAT42", 15, "middle", "#8b0000", True)
text(640, yi + 36, "anode", 12, "middle", "#555"); text(690, yi + 36, "cathode", 12, "middle", "#555")
text(660, yi + 52, "(band towards the cable)", 12, "middle", "#555", italic=True)

JX, JY = 990, 330
pins_j = [("2", "IN", 0), ("4", "VCC", 1), ("3", "OUT", 2), ("1", "GND", 3)]
add(f'<rect x="{JX}" y="{JY-30}" width="70" height="{4*70+10}" fill="#fff8dc" stroke="#555" stroke-width="2"/>')
text(JX + 35, JY - 40, "J4", 17, "middle", bold=True)
jy = {}
for num, nm, k in pins_j:
    y = JY + k * 70 + 10
    jy[nm] = y
    line(JX - 30, y, JX, y, "#555")
    text(JX + 8, y + 5, f"{num} {nm}", 14, bold=True)
poly([(760, yi), (800, yi), (800, jy["IN"]), (JX - 30, jy["IN"])])

xo, yo = py["GPIO10"]
QX, QY = 900, 760
BASE = (QX - 44, QY)
poly([(xo + 7, yo), (70, yo), (70, QY), (450, QY)])
text(90, QY - 10, "GPIO10 = OUT", 14, c="#1a7f37", bold=True)
res_h(450, 600, QY, "R3", "2.2 kΩ")
line(600, QY, BASE[0], QY); dot(700, QY)
res_v(700, QY, 890, "R4", "270 kΩ"); gnd(700, 890)
npn(QX, QY)
text(QX + 44, QY - 4, "Q1", 16, bold=True, c="#8b0000"); text(QX + 44, QY + 15, "BC337", 14, c="#8b0000")
text(QX - 44, QY - 8, "B", 12, c="#8b0000"); text(QX + 20, QY - 46, "C", 12, c="#8b0000"); text(QX + 20, QY + 56, "E", 12, c="#8b0000")
gnd(QX + 14, QY + 44)
CX, CY = QX + 14, jy["OUT"]
line(QX + 14, QY - 44, CX, CY); dot(CX, CY)
line(CX, CY, JX - 30, CY)
res_v(CX, jy["VCC"], CY, "R5", "10 kΩ")
line(CX, jy["VCC"], JX - 30, jy["VCC"])
text(CX - 22, jy["VCC"] + 22, "pocket VCC (Sharp)", 12, "end", "#c0392b")
gnd(JX - 30, jy["GND"])

def cable(x, y, title, rows, note):
    add(f'<rect x="{x}" y="{y}" width="370" height="{48 + 28*len(rows) + (24 if note else 0)}" rx="8" fill="#f7f7f7" stroke="#999"/>')
    text(x + 14, y + 26, title, 16, bold=True)
    for i, (j, p, s, c) in enumerate(rows):
        yy = y + 54 + i * 28
        text(x + 14, yy, j, 14, c=c, bold=True); text(x + 110, yy, "→", 14, c="#555"); text(x + 140, yy, p, 14, bold=True); text(x + 205, yy, s, 13, c="#444")
    if note: text(x + 14, y + 52 + 28 * len(rows), note, 12, c="#a33", italic=True)
cable(1110, 110, "Sharp cable (11-pin connector)",
      [("J4.1 GND", "pin 3", "GND", "#222"), ("J4.2 IN", "pin 7", "MT OUT (data from pocket)", "#1a7f37"),
       ("J4.3 OUT", "pin 6", "XIN (data to pocket)", "#1a7f37"), ("J4.4 VCC", "pin 2", "pocket Vcc", "#c0392b")],
      "Other pins not connected. PC-1260/1261, PC-E500.")
cable(1110, 330, "TI-74 cable (10-pin DOCK-BUS)",
      [("J4.1 GND", "pin 10", "GND", "#222"), ("J4.2 IN", "pin 6", "D3 (data from the TI)", "#1a7f37"),
       ("J4.3 OUT", "pin 3", "D0 (data to the TI)", "#1a7f37"), ("J4.4 VCC", "–", "not connected", "#c0392b")],
      "The TI has internal 2.2 kΩ pull-ups on D0 and D3.")
add('<rect x="1110" y="560" width="370" height="120" rx="8" fill="#f7f7f7" stroke="#999"/>')
text(1124, 586, "BC337 (TO-92)", 16, bold=True)
text(1124, 610, "flat side towards you, leads down:", 13, c="#444")
for i, l in enumerate("CBE"):
    add(f'<rect x="{1200+i*50}" y="620" width="36" height="40" fill="#333" rx="4"/>')
    text(1218 + i * 50, 645, l, 16, "middle", "#fff", True)
text(1124, 672, "C collector · B base · E emitter", 12, c="#444")

add('<rect x="30" y="930" width="1450" height="1" fill="#ccc"/>')
notes = ["Input: pocket line low → D1 conducts → GPIO3 ≈ 0.3–0.6 V; line high → D1 off, GPIO3 = 3.3 V through R2. The ESP32 never sees the 5–6 V of the pocket.",
         "Output: GPIO10 high → Q1 conducts → pocket line to GND; GPIO10 low (idle) → line high through R5 (Sharp) or the internal pull-up (TI-74). Firmware: TAPE_OUT_INVERTED 1.",
         "Parts: D1 1N4148 or Schottky BAT42/43/85 · R2 33 kΩ · R3 2.2 kΩ · R4 270 kΩ · R5 10 kΩ · Q1 BC337 (or BC547, 2N3904) · J4 4-pin connector. ESP32 powered from USB, never from the pocket."]
for i, n in enumerate(notes):
    text(30, 955 + i * 20, n, 13, c="#333")
add('</svg>')
open(OUT, "w").write("\n".join(o))
print("ok")
