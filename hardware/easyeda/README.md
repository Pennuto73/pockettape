# PocketTape schematic for EasyEDA

`pockettape-easyeda.json` is the complete PocketTape wiring (ESP32-C3, SD reader, display,
joystick, tape interface and cables) in the native **EasyEDA Standard** format. The KiCad version in
[`../kicad/`](../kicad/) is generated from the same data.

The base board (PCB) is a separate EasyEDA project: the generic ESP32-C3 Super Mini board with
display, joystick, SD reader and a small prototyping area, on OSHWLab:
https://oshwlab.com/paolo.iocco/project_hsazzzwu. The tape interface (input clamp
and output transistor) is not on that PCB: it is built on its prototyping area.

To open it:
- *File → Open → EasyEDA...* and choose the `.json` file;
- or *File → EasyEDA Source*, paste the content of the file and press **Apply**.

Connections are made with net labels attached to a short wire on each pin (same name = same wire).
J5 (Sharp) and J6 (TI-74) are the two cables: they plug **one at a time** into connector J4.

The 20 nets are checked against the netlist of the KiCad schematic, which in turn matches the pins
in `firmware/PocketTape/config.h` (PCB wiring: joystick VRx on GPIO1, VRy on GPIO0).

Regenerating it:

```bash
python3 tools/gen_schematic_easyeda.py hardware/easyeda/pockettape-easyeda.json
```

This file is generated directly in the EasyEDA format because EasyEDA's KiCad import loses the pin
connections.
