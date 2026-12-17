# Schema PocketTape

| File | Uso |
|---|---|
| `pockettape.sch` + `pockettape.lib` | **EasyEDA Standard**: *File → Apri → KiCad*, seleziona insieme i due file |
| `pockettape-cache.lib` | stessa libreria, con il nome che KiCad 5 cerca accanto allo schema |
| `pockettape.kicad_sch` | KiCad 6/7 e EasyEDA Pro |
| `pockettape.pdf` | lo schema da guardare o stampare |

I collegamenti sono fatti con **etichette di rete** (nomi uguali = stesso filo).
J5 (Sharp) e J6 (TI-74) sono i due cavi: si collegano **uno alla volta** al connettore J4.
I collegamenti sono stati verificati estraendo la netlist con KiCad 7.

Per EasyEDA Standard e' meglio lo schema nativo in `../easyeda/pockettape-easyeda.json`:
l'importazione KiCad di EasyEDA perde i collegamenti ai pin.
