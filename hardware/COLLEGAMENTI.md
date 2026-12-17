# Collegamenti hardware

PocketTape è composto da:

- **ESP32-C3 Super Mini** con **lettore SD**, **display Nokia 5110** e **joystick**;
- una **scheda di interfaccia nastro** comune, con connettore a 4 pin;
- **due cavi**, uno per i pocket **Sharp** (connettore a 11 pin) e uno per il **TI-74** (DOCK-BUS),
  da collegare **uno alla volta**.

## Componenti

| Q.tà | Componente | Note |
|---|---|---|
| 1 | ESP32-C3 Super Mini | |
| 1 | Lettore SD SPI (es. LC Studio) | alimentato dal pin +5 (regolatore a bordo) o da +3.3 |
| 1 | Display Nokia 5110 (PCD8544, 84×48) | versione a 3,3 V |
| 1 | Resistenza 330 Ω | retroilluminazione del display |
| 1 | Joystick analogico stile PS2 (es. KY-023) | alimentato a 3V |
| **Interfaccia nastro** | | |
| 1 | Transistor NPN **BC337** (vanno bene anche BC547, 2N3904) | uscita open-collector |
| 1 | Diodo **1N4148** (oppure Schottky BAT42, BAT43, BAT85) | ingresso, catodo verso il cavo |
| 1 | Resistenza **33 kΩ** | pull-up dell'ingresso verso 3V3 |
| 1 | Resistenza **10 kΩ** | pull-up dell'uscita verso la Vcc del pocket |
| 1 | Resistenza **2,2 kΩ** | base del transistor |
| 1 | Resistenza **270 kΩ** | base verso massa |
| 1 | Connettore a 4 pin | scheda ↔ cavi |
| **Cavi** | | |
| 1 | Connettore maschio a 11 pin, passo 2,54 mm | cavo Sharp |
| 1 | Connettore per il DOCK-BUS a 10 pin | cavo TI-74 |
| | Cavetti e millefori | |

## Riepilogo dei pin dell'ESP32-C3

| GPIO | Uso |
|---|---|
| 0 | joystick VRy (analogico) |
| 1 | joystick VRx (analogico) |
| 2 | joystick SW (pressione) |
| 3 | **IN** dell'interfaccia nastro (registrazione) |
| 4, 5, 6, 7 | SPI: SCK, MISO, MOSI, CS della SD (SCK e MOSI anche al display) |
| 8 | LED integrato |
| 9 | RST del display (e tasto BOOT della scheda) |
| 10 | **OUT** dell'interfaccia nastro (riproduzione) |
| 20, 21 | display SCE, D/C |

Tutti i pin si cambiano in `firmware/SharpTape/config.h`.

Posizione dei pin sul Super Mini, **lato componenti verso di te, USB in alto**, con la funzione
di ogni pin:

```
                                 ┌────────┐
                                 │  USB   │
                        ┌────────┴────────┴────────┐
SD MISO               ──○ 5                     5V ○── +5 lettore SD
SD MOSI + LCD DN      ──○ 6                      G ○── GND comune (SD, LCD, joystick, nastro)
SD CS                 ──○ 7                     3V ○── 3V3: LCD, joystick, pull-up IN
LED blu (sul modulo)  ──○ 8                      4 ○── SD SCK + LCD SCLK
LCD RST (tasto BOOT)  ──○ 9      ESP32-C3        3 ○── IN nastro  (registrazione)
OUT nastro (NPN)      ──○ 10    Super Mini       2 ○── joystick SW
LCD SCE               ──○ 20                     1 ○── joystick VRx
LCD D/C               ──○ 21                     0 ○── joystick VRy
                        └──────────────────────────┘
```

## Lettore SD

```
  Lettore SD         ESP32-C3
  GND  ───────────── G
  +5   ───────────── 5V     (regolatore del modulo; in alternativa +3.3 → 3V, +5 scollegato)
  SCK  ───────────── GPIO4
  MISO ───────────── GPIO5
  MOSI ───────────── GPIO6
  CS   ───────────── GPIO7
```

Scheda formattata **FAT32**. Il firmware usa l'SPI a 20 MHz e scrive un settore alla volta (vedi
README).

## Display Nokia 5110

Condivide con la SD le linee **SCK (GPIO4)** e **MOSI (GPIO6)**.

```
  Display (retro)          ESP32-C3
  1 VCC  ───────────────── 3V
  2 GND  ───────────────── G
  3 SCE  ───────────────── GPIO20
  4 RST  ───────────────── GPIO9  (reset del display a ogni avvio dell'ESP32)
  5 D/C  ───────────────── GPIO21
  6 DN   ───────────────── GPIO6  (MOSI, insieme alla SD)
  7 SCLK ───────────────── GPIO4  (SCK,  insieme alla SD)
  8 LED  ──── 330 Ω ────── 3V   (se non si accende, porta la resistenza su GND)
```

- **GPIO20 e GPIO21** sono liberi solo con **USB CDC On Boot: Enabled**: se l'opzione è
  disattivata il firmware non compila e lo dice esplicitamente.
- **RST su GPIO9**, condiviso con il tasto **BOOT**: il firmware lo pilota in **open-drain** (lo
  porta solo basso), così premere BOOT non crea cortocircuiti; al massimo resetta il display.
- Rotazione di 180° (`LCD_ROTATE_180`, 0 sul PCB: display montato dritto) e contrasto si impostano in
  `config.h` e dalla pagina web.

## Joystick (comandi)

Sul PCB gli assi sono collegati al contrario della prima breadboard: **VRx su GPIO1, VRy su GPIO0**
(`PIN_JOY_X 1`, `PIN_JOY_Y 0` in `config.h`).

```
  Joystick        ESP32-C3     Funzione
  GND   ───────── G
  +5V   ───────── 3V           (NON 5V!)
  VRx   ───────── GPIO1        sinistra / destra: schermata REC ⟷ CENTRO ⟷ PLAY
  VRy   ───────── GPIO0        su / giù: lista dei file nella schermata PLAY
  SW    ───────── GPIO2        pressione: avvia / ferma REC o PLAY
```

- **Alimentazione a 3V**, anche se sul modulo c'è scritto +5V: a 5 V gli ingressi dell'ESP32
  riceverebbero più di quanto sopportano.
- **Non toccare il joystick all'accensione**: il firmware misura la posizione di riposo e il GPIO2
  è un pin di avvio.
- Assi scambiati: caselle nella pagina web (Impostazioni) oppure `JOY_INVERT_X` / `JOY_INVERT_Y`.

## Interfaccia nastro: scheda comune

Una sola scheda per tutti i pocket. Ingresso a diodo (adatto a qualsiasi tensione del pocket) e
uscita open-collector alimentata dal pocket.

```
                 SCHEDA DI INTERFACCIA NASTRO

  connettore
  a 4 pin
                       ┌──────────────── 3V3 (ESP32)
                     33 kΩ
                       │
  IN  ───────|◄────────┴──────────────── GPIO3
           catodo    anodo
           (1N4148 o Schottky BAT42/43/85: fascia verso il cavo)

  VCC ───────────────┐                    (Vcc del pocket, dal cavo)
                    10 kΩ
                     │
  OUT ───────────────┤ collettore
                     │ NPN BC337
                     ├── base ──┬── 2,2 kΩ ──── GPIO10
                     │          └── 270 kΩ ──── GND
                     │ emettitore
  GND ───────────────┴─────────────────────────── G
```

Piedinatura del BC337 (TO-92, lato piatto verso di te, piedini in basso): **C B E** da sinistra a
destra. Conviene verificarla con un tester per componenti.

**Come funziona**

- **IN → GPIO3**: quando il pocket porta la linea bassa il diodo conduce e il GPIO3 legge una
  tensione bassa; quando la linea è alta (qualsiasi tensione sopra 3,3 V) il diodo si blocca e il
  GPIO3 legge 3,3 V grazie al pull-up. L'ESP32 non vede mai i 5–6 V del pocket, e a ESP32 spento non
  passa corrente verso il pocket.
- **GPIO10 → OUT**: il transistor porta la linea del pocket a massa o la rilascia; il livello alto lo
  dà il pull-up da 10 kΩ verso la **Vcc del pocket** (pin VCC del connettore; con il TI-74 il
  pull-up da 2,2 kΩ interno al TI). La resistenza da 270 kΩ tiene spento il transistor mentre
  l'ESP32 si avvia.
- A riposo il GPIO10 è basso: transistor spento, linea del pocket **alta**.
- Il transistor inverte il segnale. Con i formati Sharp e TI conta la durata degli impulsi, non la
  polarità; in caso di problemi c'è **"Inverti il segnale in riproduzione"** nella pagina web.

**Valori calcolati**

| Punto | 1N4148 + 33 kΩ | Schottky (BAT42/43/85) + 33 kΩ |
|---|---|---|
| Corrente nel diodo, linea bassa | circa 0,09 mA | circa 0,09 mA |
| Caduta sul diodo | circa 0,5 V | circa 0,15–0,2 V |
| GPIO3 con linea bassa (uscita del pocket 0,1–0,2 V) | circa 0,6–0,7 V | circa 0,3–0,4 V |

- La soglia garantita dell'ESP32-C3 per il livello basso è circa 0,8 V: con il 1N4148 il margine
  è piccolo ma sufficiente, con uno Schottky è ampio.
- Fronte di salita sull'ingresso: circa 1 µs (33 kΩ × 20–30 pF), contro semiperiodi di 125 µs e
  oltre. Tieni corti i fili tra diodo e GPIO3.
- Uscita: corrente di base circa 1,2 mA; corrente di collettore circa 0,6 mA con lo Sharp
  (10 kΩ verso 5–6 V) e circa 2,3 mA con il TI-74 (2,2 kΩ interna). Il BC337 è ben saturo e la
  linea bassa sta sotto 0,1 V.

**Collaudo della scheda**

1. **IN collegato a GND**: il GPIO3 deve stare **sotto circa 0,65 V** (circa 0,3 V con uno
   Schottky). Se è più alto, sostituisci il 1N4148 con uno Schottky.
2. **Uscita**: collega VCC della scheda a 5 V. Con il GPIO10 basso (a riposo) OUT sta a 5 V; con il
   GPIO10 alto OUT scende sotto 0,1 V.

**Connettore della scheda (4 pin)**: GND, IN, OUT, VCC.

## Cavo Sharp (connettore a 11 pin)

Pocket Sharp con connettore a 11 pin (PC-1260/1261/1262, PC-1350, PC-140x, PC-E500, ...), lo stesso
dell'interfaccia CE-126P.

| Scheda | Pin Sharp | Segnale |
|---|---|---|
| GND | **3** | GND |
| IN | **7** | MT OUT (dati verso la "cassetta", registrazione) |
| OUT | **6** | XIN (dati dalla "cassetta", riproduzione) |
| VCC | **2** | Vcc del pocket (pull-up dell'uscita) |

Gli altri pin (1, 4, 5, 8, 9, 10, 11) restano scollegati.

> ⚠️ **Verifica prima di collegare**, con il tester e il pocket acceso:
> - il pin 3 è in continuità con il negativo delle pile;
> - tra pin 3 e pin 2 c'è la tensione di alimentazione (circa 4,5–6 V);
> - durante un `CSAVE` il pin 7 "si muove" (tensione intermedia e instabile).
>
> La numerazione cambia a seconda del verso in cui guardi il connettore: trova prima GND e Vcc.
>
> Fonti: il manuale del PC-G850V(S) (appendice A) dà, in modalità nastro, pin 2 VCC (+5 V), pin 3
> GND, pin 6 XIN (ingresso), pin 7 XOUT (uscita); il manuale di servizio del PC-E500 conferma
> pin 2 = VCC e pin 3 = GND sul connettore a 11 pin.
>
> Orientamento, dal manuale del PC-G850V(S): guardando il **fianco sinistro** del
> pocket, il pin 1 è il più a sinistra e il pin 11 il più a destra. Con il pocket appoggiato sul
> tavolo questo dovrebbe mettere il pin 1 verso il **bordo lontano da te** (lato display), ma non è
> confermato per PC-1261 e PC-E500. Se conti al contrario, il pin 3 diventa il terzo dall'altro
> capo (cioè il pin 9): la continuità con il negativo delle pile ti dice subito quale è giusto.

Il connettore del pocket è femmina, passo 2,54 mm: una strip di pin header maschio incollata su un
pezzetto di millefori (o in un guscio stampato in 3D) tiene meglio e non si inserisce al contrario.

## Cavo TI-74 (DOCK-BUS a 10 pin)

Connettore DOCK-BUS sul retro del TI-74: 10 contatti in fila, con un incavo quadrato **al centro**
che serve da chiave. Il manuale TI (figura 7, pagina 18) lo disegna così, senza dire da che lato è
guardato:

```
              ┌────┐
   ┌──────────┘    └──────────┐
   │  ○ ○ ○ ○ ○ ○ ○ ○ ○ ○     │
   └──────────────────────────┘
      1 2 3 4 5 6 7 8 9 10
```

Il progetto CIduino7 indica, guardando il retro della calcolatrice, il pin 1 verso il lato sinistro
e il pin 10 verso il lato destro. Le due fonti non bastano a escludere un connettore visto "allo
specchio": **il pin 10 (GND) va confermato con il tester**, come descritto più sotto.

| Pin | Segnale (manuale TI) | Uso nel cavo |
|---|---|---|
| 1 | PO, +6 V dalle pile | **non collegare** |
| 2 | PI, alimentazione verso il TI | non collegare |
| **3** | D0 | **OUT** della scheda (dati verso il TI, riproduzione) |
| 4 | D1 | non collegare |
| 5 | D2 | non collegare |
| **6** | D3 | **IN** della scheda (dati dal TI, registrazione) |
| 7 | HSK | non collegare |
| 8 | BAV | non collegare |
| 9 | RESET | non collegare |
| **10** | GND | **GND** della scheda |

| Scheda | Pin TI-74 |
|---|---|
| GND | **10** |
| IN | **6** (D3) |
| OUT | **3** (D0) |
| VCC | **non collegato** |

- **VCC non collegato**: il TI-74 ha già, sullo stesso connettore, pull-up da **2,2 kΩ verso la sua
  VDD** su tutte le linee dati (schema del manuale, pagina 28). L'unica alimentazione disponibile sul
  DOCK-BUS è PO (+6 V dalle pile), più alta della tensione della CPU: un pull-up verso PO farebbe
  entrare corrente nel TI attraverso le sue protezioni interne.
- **Modalità nastro**: nel funzionamento normale il DOCK-BUS è un bus a 4 bit con handshake per le
  periferiche intelligenti (CI-7, stampante); per il nastro il TI-74 usa invece D3 come uscita e D0
  come ingresso del segnale, come fa l'interfaccia CIduino7. Formato: bit 0 = un semiperiodo da
  700 µs, bit 1 = due semiperiodi da 350 µs.

> ⚠️ **Trova il pin 10 prima di collegare.**
> 1. Pile inserite, TI-74 spento: uno dei due contatti estremi è in **continuità con il negativo
>    delle pile**. Quello è il **pin 10 (GND)**; l'altro estremo è il pin 1 (PO).
> 2. Conferma: tra pin 1 e pin 10 leggi la tensione delle pile (circa 6 V).
> 3. Conta da lì: il pin 6 (D3) è il quinto contatto partendo dal pin 10, il pin 3 (D0) l'ottavo.
> 4. A TI-74 acceso e niente collegato, tra pin 3 e pin 10 e tra pin 6 e pin 10 leggi circa 4–5 V
>    (il pull-up interno).

Fonti: *TI-74 BASICALC Technical Data Manual* (pinout a pagina 17–18, schema a pagina 28);
progetto CIduino7 (github.com/molleraj/ti95interface) per l'uso di D0/D3 in modalità nastro.

## Note importanti

- **Alimentazione**: l'ESP32 si alimenta **dall'USB** (o da un power bank), **mai** dal pocket.
- **Un cavo alla volta**: Sharp e TI-74 usano gli stessi pin della scheda.
- **Masse in comune**: il GND del pocket arriva alla scheda tramite il cavo.
- **Pin di strapping dell'ESP32-C3**: GPIO2, GPIO8 e GPIO9 influiscono sull'avvio. Qui sono usati
  per la pressione del joystick (2), il LED (8) e il RST del display (9), che non forzano il livello
  all'avvio; evita di usarli per i segnali del nastro.

## Alternative per lo Sharp (versioni precedenti)

Prima della scheda comune lo Sharp si poteva collegare anche così. Restano valide, ma non vanno bene
per il TI-74 (che ha linee open-drain con pull-up interno).

**Solo resistenze**

```
  pin 7  MT OUT ───── 10 kΩ ────┬──────── GPIO3
                               R2   (15 kΩ con Vcc 4,5–5,5 V; 12 kΩ con 5,5–6 V)
  pin 3  GND  ──────────────────┴──────── G
  pin 6  XIN  ──────── 2,2 kΩ ──────────── GPIO10
```

Funziona se l'ingresso XIN riconosce 3,3 V come livello alto (va verificato).

**Integrati 74xx**: 74HC4050 alimentato a 3,3 V da MT OUT a GPIO3; 74HCT125 alimentato dalla Vcc
del pocket (pin 2) da GPIO10 a XIN. Condensatore da 100 nF vicino a ogni integrato, ingressi non
usati a GND, `/OE` non usati del 74HCT125 a VCC. Le versioni 74HC (senza **T**) non vanno bene per
XIN.

## Modifica dell'antenna del Super Mini (facoltativa)

Il Super Mini riceve e trasmette debole (nelle prove: -62/-69 dBm a pochi metri dal router).
Modifica documentata (Elektor Labs, forum Annex RDS, Hackaday, CNX Software): un filo di rame di
**31 mm** (es. argentato da 1 mm) con un piccolo anello di circa 5 mm alla base e il resto dritto
in verticale, saldato **alle due estremita' dell'antenna ceramica**, che resta al suo posto.
Guadagno riportato: +6..+10 dB. Fonte con foto:
https://www.elektormagazine.com/labs/esp32-c3-supermini-antenna-mod
