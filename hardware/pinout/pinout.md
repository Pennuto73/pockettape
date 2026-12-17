# PocketTape - pinout (ESP32-C3 Super Mini, display Nokia 5110, joystick KY-023, lettore microSD)

Fonte: firmware/SharpTape/config.h dello sketch in uso (cablaggio del PCB). Numeri GPIO dell'ESP32-C3.

## ESP32-C3 Super Mini - posizione fisica dei pin
Vista dal lato componenti, connettore USB in alto, antenna in basso.

Colonna sinistra (dall'alto in basso) | Colonna destra (dall'alto in basso)
GPIO5  - SD MISO                      | 5V   - +5 del lettore SD
GPIO6  - SD MOSI + display DN         | G    - GND comune
GPIO7  - SD CS                        | 3V3  - display VCC, joystick +, pull-up IN nastro
GPIO8  - LED blu sul modulo (libero)  | GPIO4 - SD SCK + display SCLK
GPIO9  - display RST (tasto BOOT)     | GPIO3 - IN nastro (registrazione)
GPIO10 - OUT nastro (base NPN)        | GPIO2 - joystick SW
GPIO20 - display SCE                  | GPIO1 - joystick VRx
GPIO21 - display D/C                  | GPIO0 - joystick VRy

## Tabella per GPIO
GPIO0  joystick VRy (analogico)
GPIO1  joystick VRx (analogico)
GPIO2  joystick SW (pressione, pull-up interno)
GPIO3  IN interfaccia nastro (registrazione)
GPIO4  SPI SCK: SD SCK e display SCLK
GPIO5  SPI MISO: SD MISO
GPIO6  SPI MOSI: SD MOSI e display DN
GPIO7  SD CS
GPIO8  LED blu sul modulo (attivo basso)
GPIO9  display RST (open-drain, condiviso con il tasto BOOT)
GPIO10 OUT interfaccia nastro (riproduzione, base del transistor NPN)
GPIO20 display SCE (richiede "USB CDC On Boot: Enabled")
GPIO21 display D/C (richiede "USB CDC On Boot: Enabled")

## Lettore microSD (SPI)
Modulo SD -> ESP32-C3
GND  -> G
+5   -> 5V   (regolatore sul modulo; in alternativa +3.3 -> 3V3 e +5 scollegato)
CS   -> GPIO7
MOSI -> GPIO6 (in comune con DN del display)
SCK  -> GPIO4 (in comune con SCLK del display)
MISO -> GPIO5
SPI SD a 20 MHz, scheda formattata FAT32.

## Display Nokia 5110 (PCD8544, 84x48), modulo blu
Pin modulo -> ESP32-C3
1 VCC  -> 3V3
2 GND  -> G
3 SCE  -> GPIO20
4 RST  -> GPIO9
5 D/C  -> GPIO21
6 DN   -> GPIO6 (MOSI, insieme alla SD)
7 SCLK -> GPIO4 (SCK, insieme alla SD)
8 LED  -> resistenza 330 ohm -> 3V3 (retroilluminazione)
Nota: sui moduli rossi l'ordine dei pin e' diverso: collegare per nome, non per numero.
SPI display a 4 MHz; sul PCB il display e' montato dritto (LCD_ROTATE_180 0).

## Joystick PS2 (KY-023)
Connettore del modulo (5 pin, ordine stampato sul KY-023; verificare sul proprio esemplare):
1 GND, 2 +5V, 3 VRx, 4 VRy, 5 SW

Joystick -> ESP32-C3
GND  -> G
+5V  -> 3V3   (alimentare a 3,3 V, NON 5 V)
VRx  -> GPIO1 (sinistra/destra: schermate REC / CENTRO / PLAY)
VRy  -> GPIO0 (su/giu' nella lista dei file)
SW   -> GPIO2 (pressione: avvia / ferma; pull-up interno, premuto = basso)
Sul PCB gli assi sono invertiti rispetto alla prima breadboard: PIN_JOY_X 1, PIN_JOY_Y 0.

Parametri: JOY_ENABLED 1, JOY_INVERT_X 1, JOY_INVERT_Y 0, JOY_THRESHOLD 1000, JOY_RELEASE 800
(scala 0..4095). Le inversioni si possono cambiare anche dalla pagina web.
Non toccare il joystick all'accensione: il firmware misura la posizione di riposo.
Durante REC e PLAY gli assi non vengono letti (resta attiva solo la pressione SW per fermare);
durante un download il joystick e' ignorato.

## Alimentazione
ESP32-C3 alimentato dall'USB, mai dal pocket. GND in comune tra tutti i moduli.
