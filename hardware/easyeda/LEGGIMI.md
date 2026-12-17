# Schema PocketTape per EasyEDA Standard

`pockettape-easyeda.json` e' lo schema nel formato nativo di EasyEDA Standard (non passa
dall'importazione KiCad, che perde i collegamenti ai pin).

Aprirlo:
- *File → Open → EasyEDA...* e scegli il file `.json`;
- in alternativa *File → EasyEDA Source*, incolla il contenuto del file e premi **Apply**.

I collegamenti sono fatti con etichette di rete agganciate a un breve filo su ogni pin.
Le 20 reti sono verificate contro la netlist dello schema KiCad (`../kicad/`), che a sua volta
corrisponde ai pin di `firmware/SharpTape/config.h` (cablaggio del PCB: joystick VRx su GPIO1,
VRy su GPIO0).
Rigenerazione: `python3 tools/genera_schema_easyeda.py hardware/easyeda/pockettape-easyeda.json`
