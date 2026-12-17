# Schema PocketTape nel formato nativo di EasyEDA Standard (JSON), dagli stessi dati di genera_schema.py.
# Formato: easyeda-documents/Open-File-Format/schematic.md. 1 pixel EasyEDA = 10 mil.
# Uso: python3 tools/genera_schema_easyeda.py hardware/easyeda/pockettape-easyeda.json
import sys, os, json, runpy, tempfile, uuid
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1]
tmp = tempfile.mkdtemp()
sys.argv = [os.path.join(HERE, "genera_schema.py"), tmp, os.path.join(tmp, "x.kicad_sch")]
G = runpy.run_path(os.path.join(HERE, "genera_schema.py"))
syms, placements, notes = G["syms"], G["placements"], G["notes"]

gid = [0]
def ID():
    gid[0] += 1
    return "gge%d" % gid[0]
def P(v):  # mil -> pixel
    v = v / 10.0
    return ("%d" % v) if v == int(v) else ("%.1f" % v)

ELEC = {'W': 4, 'w': 4, 'B': 3, 'I': 1, 'O': 2, 'P': 0, 'N': 0, 'U': 0}
COL = "#880000"
shapes, labels_out, wires_out, pins_out = [], [], [], []

def lib_shapes(sd, X, Y):
    out = []
    for line in sd["body"].split("\n"):
        t = line.split()
        if t[0] == 'S':
            x1, y1, x2, y2 = map(int, t[1:5])
            ax, ay = X + min(x1, x2), Y - max(y1, y2)
            w, h = abs(x2 - x1), abs(y2 - y1)
            fill = "#FFFFCC" if t[-1] == 'f' else "none"
            out.append("R~%s~%s~~~%s~%s~%s~1~0~%s~%s" % (P(ax), P(ay), P(w), P(h), COL, fill, ID()))
        elif t[0] == 'P':
            n = int(t[1]); pts = list(map(int, t[5:5 + 2 * n]))
            s = " ".join("%s %s" % (P(X + pts[i]), P(Y - pts[i + 1])) for i in range(0, 2 * n, 2))
            if t[-1] == 'F':
                out.append("PG~%s~%s~1~0~%s~%s" % (s, COL, COL, ID()))
            else:
                out.append("PL~%s~%s~1~0~none~%s" % (s, COL, ID()))
        elif t[0] == 'C':
            x, y, r = map(int, t[1:4])
            out.append("C~%s~%s~%s~%s~1~0~none~%s" % (P(X + x), P(Y - y), P(r), COL, ID()))
    return out

def pin_str(ref, pn, num, x, y, ln, o, t, X, Y, ic):
    ax, ay = X + x, Y - y               # punto di collegamento (pin dot), in mil
    pins_out.append((ref, num, ax, ay))
    if o == 'R':   path, nx, ny, na = "M %s %s h %s" % (P(ax), P(ay), P(ln)), ax + ln + 30, ay + 25, "start"
    elif o == 'L': path, nx, ny, na = "M %s %s h -%s" % (P(ax), P(ay), P(ln)), ax - ln - 30, ay + 25, "end"
    elif o == 'U': path, nx, ny, na = "M %s %s v -%s" % (P(ax), P(ay), P(ln)), ax + 30, ay - ln, "start"
    else:          path, nx, ny, na = "M %s %s v %s" % (P(ax), P(ay), P(ln)), ax + 30, ay + ln, "start"
    if o in 'RL':
        mx, my, ma = ax + (ln / 2 if o == 'R' else -ln / 2), ay - 20, "middle"
    else:
        mx, my, ma = ax + 30, ay + (-ln / 2 if o == 'U' else ln / 2), "start"
    name = pn if pn != "~" else str(num)
    namevis = 1 if (pn != "~" and ic) else 0
    return ("P~show~%d~%d~%s~%s~~%s^^%s~%s^^%s~%s^^%d~%s~%s~0~%s~%s~~6pt^^1~%s~%s~0~%d~%s~~5pt^^0~%s~%s^^0~"
            % (ELEC[t], num, P(ax), P(ay), ID(), P(ax), P(ay), path, COL,
               namevis, P(nx), P(ny), name, na, P(mx), P(my), num, ma, P(ax), P(ay)))

for (libname, ref, value, X, Y, nets) in placements:
    sd = syms[libname]
    f = sd["fields"]
    ic = libname not in ("R", "D", "Q_NPN_CBE")
    parts = ["LIB~%s~%s~package`%s`pre`%s?`name`%s`spiceSymbolName`%s`~~0~%s"
             % (P(X), P(Y), libname, sd["ref"], value.replace("`", "'"), libname, ID())]
    parts.append("T~P~%s~%s~0~#000080~Arial~6pt~~~~comment~%s~1~middle~%s" % (P(X + f[0]), P(Y - f[1]), ref, ID()))
    parts.append("T~N~%s~%s~0~#000080~Arial~6pt~~~~comment~%s~1~middle~%s" % (P(X + f[2]), P(Y - f[3]), value, ID()))
    parts += lib_shapes(sd, X, Y)
    for (pn, num, x, y, ln, o, t) in sd["pins"]:
        parts.append(pin_str(ref, pn, num, x, y, ln, o, t, X, Y, ic))
    shapes.append("#@$".join(parts))
    for (pn, num, x, y, ln, o, t) in sd["pins"]:
        ax, ay = X + x, Y - y
        net = nets.get(num)
        if net is None:
            shapes.append("O~%s~%s~%s~M %s %s L %s %s M %s %s L %s %s~#33cc33"
                          % (P(ax), P(ay), ID(), P(ax - 40), P(ay - 40), P(ax + 40), P(ay + 40),
                             P(ax + 40), P(ay - 40), P(ax - 40), P(ay + 40)))
            continue
        d = {'R': (-1, 0), 'L': (1, 0), 'U': (0, 1), 'D': (0, -1)}[o]
        bx, by = ax + d[0] * 300, ay + d[1] * 300
        shapes.append("W~%s %s %s %s~#008800~1~0~none~%s" % (P(ax), P(ay), P(bx), P(by), ID()))
        wires_out.append((ax, ay, bx, by))
        rot, anchor = {(-1, 0): (0, "end"), (1, 0): (0, "start"), (0, 1): (90, "end"), (0, -1): (90, "start")}[d]
        shapes.append("N~%s~%s~%d~#000080~%s~%s~%s~%s~%s~Times New Roman~7pt"
                      % (P(bx), P(by), rot, net, ID(), anchor, P(bx), P(by)))
        labels_out.append((bx, by, net))

for (x, y, text, size) in notes:
    shapes.append("T~L~%s~%s~0~#0000FF~Arial~%dpt~~~~comment~%s~1~start~%s"
                  % (P(x), P(y), 7 if size <= 50 else 9, text.replace("~", "-"), ID()))

doc = {
    "head": {"docType": "1", "editorVersion": "6.5.22", "newgId": True, "c_para": {"Prefix Start": "1"},
             "c_spiceCmd": None, "hasIdFlag": True, "uuid": uuid.uuid4().hex, "x": "0", "y": "0",
             "importFlag": 0, "transformList": ""},
    "canvas": "CA~1654~1170~#FFFFFF~yes~#CCCCCC~5~1654~1170~line~5~pixel~5~0~0",
    "shape": shapes,
    "BBox": {"x": 0, "y": 0, "width": 1654, "height": 1170},
    "colors": {},
}
json.dump(doc, open(OUT, "w"), ensure_ascii=False, indent=0)

# Verifica: pin, filo ed etichetta sono collegati solo se hanno lo stesso punto
parent = {}
def find(a):
    while parent.setdefault(a, a) != a: a = parent[a]
    return a
def union(a, b): parent[find(a)] = find(b)
for (ax, ay, bx, by) in wires_out: union(("pt", ax, ay), ("pt", bx, by))
for (x, y, n) in labels_out: union(("pt", x, y), ("net", n))
for (ref, num, x, y) in pins_out: union(("pin", ref, num), ("pt", x, y))
nets = {}
for (ref, num, x, y) in pins_out:
    nets.setdefault(find(("pin", ref, num)), []).append((ref, str(num)))
named = {find(k): k[1] for k in list(parent) if k[0] == "net"}
res = {named[r]: sorted(v) for r, v in nets.items() if r in named}
if len(sys.argv) > 2 or os.environ.get("NETS_OUT"):
    json.dump(res, open(os.environ.get("NETS_OUT", OUT + ".nets.json"), "w"), indent=1, sort_keys=True)
print("forme:", len(shapes), "reti con nome:", len(res))
