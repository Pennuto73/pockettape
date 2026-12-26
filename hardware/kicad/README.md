# PocketTape schematic for KiCad

The files here contain the complete PocketTape wiring, the same circuit as the EasyEDA schematic in
[`../easyeda/`](../easyeda/), for KiCad users and for printing. The base board (PCB) is the EasyEDA
project on OSHWLab: https://oshwlab.com/paolo.iocco/project_hsazzzwu.

| File | Use |
|---|---|
| `pockettape.pdf` | the schematic, to view or print |
| `pockettape.kicad_sch` | KiCad 6/7 (and EasyEDA Pro) |
| `pockettape.sch` + `pockettape.lib` | KiCad 5 (legacy format) |
| `pockettape-cache.lib` | the same library, with the name KiCad 5 looks for next to the schematic |
| `pockettape.pro` | KiCad 5 project |
| `pockettape-easyeda.zip` | `pockettape.sch` + libraries in one file |

Connections are made with **net labels** (same name = same wire).
J5 (Sharp) and J6 (TI-74) are the two cables: they plug **one at a time** into connector J4.
The connections were checked by extracting the netlist with KiCad 7.

Regenerating the files and the PDF:

```bash
python3 tools/gen_schematic.py hardware/kicad hardware/kicad/pockettape.kicad_sch
kicad-cli sch export pdf -o hardware/kicad/pockettape.pdf hardware/kicad/pockettape.kicad_sch
```

For EasyEDA Standard use the native schematic in `../easyeda/`: EasyEDA's KiCad import loses the pin
connections.
