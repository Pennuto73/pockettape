# PocketTape

Registratore a cassette **digitale** per pocket computer, basato su **ESP32-C3**:
- **Sharp** con connettore a 11 pin (PC-1261, PC-E500 e famiglia);
- **TI-74 BASICALC**, tramite il connettore DOCK-BUS.

Una sola scheda di interfaccia e due cavi, uno per tipo di pocket (vedi `hardware/COLLEGAMENTI.md`).

- **REC**: dai il comando di salvataggio sul pocket (`CSAVE`, `SAVE "CAS:..."`, `SAVE "1...."`) e il
  segnale viene salvato come file WAV su microSD.
- **PLAY**: scegli un WAV, dai il comando di caricamento sul pocket e il file viene "suonato" sul pocket.
- **Pagina web** (dal telefono o dal PC): carica, scarica, rinomina e cancella i file sulla SD,
  e comanda REC, PLAY e STOP.

I file sono WAV standard, quindi compatibili con gli archivi di programmi Sharp in rete, con gli
emulatori e con **PocketTools** (`bin2wav` / `wav2bin`) per convertire da e verso BASIC sul PC.

## Come funziona

```
 Pocket ── MT OUT ──► [partitore / 4050] ──► GPIO ──► campionamento a 44,1 kHz ──► WAV su SD
 Pocket ◄── XIN ───── [resistenza / 74HCT125] ◄── GPIO ◄── riproduzione al rate del WAV ◄── WAV su SD
```

Sul connettore a 11 pin i segnali del registratore sono già **digitali**: niente audio, niente
volume da regolare. Un timer hardware dell'ESP32 legge o scrive il pin a frequenza fissa e un buffer
circolare da 64 KB separa la temporizzazione dalle scritture su SD.

Il dispositivo **non decodifica** il formato Sharp: registra e riproduce la forma d'onda così com'è.
Per questo funziona con qualsiasi modello e formato (PC-1261, PC-E500, ecc.) senza modifiche.

## Struttura

```
firmware/SharpTape/   sketch Arduino per ESP32-C3
  config.h            pin, Wi-Fi, parametri  <-- da personalizzare
  app.cpp             logica principale, server web, SD
  tape.cpp/.h         timer e buffer per campionamento/riproduzione
  wav.h               lettura/scrittura WAV (testabile sul PC)
  webpage.h           pagina web
  lcd.cpp/.h          driver del display Nokia 5110 (PCD8544)
  font5x7.h           caratteri del display
  partitions.csv      suddivisione della flash
  build_opt.h         CRC della SD: -DUSE_SD_CRC=0 spento, =2 acceso (solo se la scheda lo accetta)
hardware/COLLEGAMENTI.md   schema, pinout, componenti
hardware/pinout/           pinout ESP32-C3, SD, display, joystick (PDF, PNG, testo)
hardware/schema-nastro/    schema illustrato della scheda nastro (PDF, PNG, SVG)
hardware/kicad/            schema elettrico KiCad e PDF
hardware/easyeda/          schema nel formato nativo di EasyEDA Standard
tools/analizza_wav.py      diagnosi di un WAV registrato (sul PC)
tools/genera_schema*.py    rigenerano gli schemi (KiCad, EasyEDA, scheda nastro)
test/test_wav.cpp          test della parte WAV (sul PC)
docs/ESP32C3_LEZIONI.md    cosa abbiamo imparato su SD, WiFi e display (da RunCPM-ESP32C3)
                           e cosa applicare qui (capitolo 10)
```

## Compilazione e caricamento

1. Arduino IDE 2.x → *Gestore schede* → installa **esp32 di Espressif** (versione 3.x).
   *Gestore librerie* → installa **SdFat** di Bill Greiman (2.3.0; va bene anche "SdFat - Adafruit Fork").
2. Scheda: **ESP32C3 Dev Module**. Per vedere i messaggi sulla seriale del Super Mini imposta
   *USB CDC On Boot: Enabled*.
3. Apri `firmware/SharpTape/SharpTape.ino`, controlla `config.h` e carica.
   Il file `partitions.csv` nella cartella dello sketch viene usato automaticamente: non va
   spostato né rinominato. Il CRC della SD si sceglie in `build_opt.h`:
   `-DUSE_SD_CRC=0` spento, `-DUSE_SD_CRC=2` acceso (il log dice "CRC attivo"). Alcune schede lo
   rifiutano (errore 0x13, CMD59: la SDSC da 2 GB in uso è tra queste). Il file va lasciato
   nella cartella anche spento: l'IDE ne tiene una copia nella cartella di compilazione e non la
   cancella se il file sparisce.

Con arduino-cli:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc firmware/SharpTape
```

## Uso

1. Formatta la microSD in FAT32 e inseriscila.
2. Accendi: l'ESP32 crea la rete Wi-Fi **PocketTape** (password `sharp1261`).
   Collegati e apri **http://192.168.4.1** (o http://pockettape.local).
   Per usare la rete di casa, imposta `WIFI_STA_SSID` e `WIFI_STA_PASS` in `config.h`:
   l'indirizzo assegnato dal router compare sul monitor seriale (115200 baud), oppure apri
   http://pockettape.local. Per un indirizzo sempre uguale imposta `WIFI_STATIC_IP`
   (es. `"192.168.2.50"`) e controlla `WIFI_GATEWAY`/`WIFI_DNS` (di solito l'indirizzo del router).
   Se la rete di casa non risponde entro 15 s, l'ESP32 torna a creare la rete PocketTape.
3. **Salvare un programma dal pocket**: premi **REC** (pagina web o joystick), poi sul pocket dai il
   comando di salvataggio (tabella sotto).

   La registrazione parte al primo fronte del segnale e si ferma da sola quando, dopo almeno 100
   fronti (`REC_MIN_EDGES`), la linea torna al livello di riposo e resta ferma per 5 s
   (`REC_SILENCE_STOP_S`).
   - Il PC-E500 manda un impulso isolato e i dati arrivano dopo una pausa di alcuni secondi: grazie
     alla soglia dei 100 fronti la registrazione non si chiude durante la pausa.
   - Il TI-74 tiene la linea bassa per circa 10 s prima e dopo i dati: in quel tempo la
     registrazione continua (al massimo `REC_HOLD_STOP_S`, 60 s, di linea ferma).

   Il file si chiama `REC_0001.WAV`, `REC_0002.WAV`, ...
4. **Caricare o verificare un programma**: dai sul pocket il comando di caricamento o di verifica,
   poi premi ▶ accanto al file nella pagina web (oppure PLAY con il joystick).

| Pocket | Salvataggio | Caricamento | Verifica |
|---|---|---|---|
| PC-1260/1261 | `CSAVE "NOME"` o `CSAVE` | `CLOAD "NOME"` o `CLOAD` | `CLOAD? "NOME"` o `CLOAD?` |
| PC-E500 | `SAVE "CAS:NOME"` | `LOAD "CAS:NOME"` | da verificare |
| TI-74 | `SAVE "1.NOME"` (nome obbligatorio) | `OLD "1.NOME"` o `OLD "1."` (il prossimo file) | `VERIFY "1.NOME"` |

Fonti: manuale del PC-1260/1261 (CSAVE, CLOAD, CLOAD?); *TI-74 Programming Reference Guide*
(SAVE, OLD, VERIFY). Per il PC-E500 i due comandi indicati sono stati provati.

### Caricare file dalla pagina web

Il file caricato dalla pagina web viene scritto direttamente sulla SD, con il Wi-Fi acceso, tramite
la libreria **SdFat** (la libreria `SD` del core aveva un errore nelle scritture di più settori).
Gli errori della scheda compaiono nel log come "SD: errore 0x.." e il contatore è anche nello
stato della pagina web (`sdErr`). Con il CRC attivo vengono rilevati anche gli errori di
trasmissione sul bus.
Il limite di dimensione è lo spazio libero sulla SD.

### Scaricare file dalla pagina web

Il download non blocca il PocketTape: il file viene inviato a pezzi mentre display, joystick e
pagina web continuano a funzionare. Durante il download il display mostra la schermata
**DOWNLOAD** (nome, KB inviati, barra, velocita') e il joystick e' ignorato; un download alla
volta, non durante REC/PLAY. A fine download il riepilogo (velocita', pause) compare nel messaggio
di stato della pagina e sul monitor seriale.

La velocita' varia molto (da circa 15 a oltre 150 KB/s): il flusso dall'ESP32 si ferma a tratti per
secondi in attesa delle conferme TCP, con qualunque codice di invio (anche con la funzione della
libreria Arduino). Il limite misurato e' il collegamento radio del Super Mini (segnale debole anche
a pochi metri): vedi la modifica dell'antenna in `hardware/COLLEGAMENTI.md`.

Nella schermata principale, tra `<REC` e `PLAY>`, le **tacche** indicano il segnale Wi-Fi
(4 = -55 dBm o meglio; `AP` = access point di riserva; `--` = Wi-Fi spento).

### Wi-Fi durante il nastro

Il Wi-Fi dell'ESP32-C3 usa lo stesso processore che temporizza il segnale e può introdurre piccoli
ritardi. L'impostazione **"Spegni il Wi-Fi durante PLAY/REC"** (pagina web, Impostazioni) li
elimina, ma alla fine dell'operazione l'ESP32 deve ricollegarsi alla rete.

Di default è **disattivata** (`DEFAULT_WIFI_OFF_DURING_TAPE false`): il Wi-Fi resta acceso e la
rete non cade. Alla fine di ogni operazione il messaggio di stato riporta il **jitter massimo**
misurato: se una registrazione o una riproduzione non riesce e il jitter è alto (decine di µs),
attiva l'impostazione.

## Collaudo passo per passo

1. **Collegamenti**: segui `hardware/COLLEGAMENTI.md` e verifica il pinout con il tester.
2. **Ingresso**: nella pagina web, il pallino *MT OUT* mostra il livello del pin in tempo reale.
   Durante un `CSAVE` deve "sfarfallare".
3. **Registrazione**: registra un programma corto, scarica il WAV e analizzalo:
   ```bash
   python3 tools/analizza_wav.py REC_0001.WAV
   ```
   Devi vedere due picchi netti nell'istogramma (es. circa 125 µs e 250 µs per il PC-1261).
   Per una verifica completa, `wav2bin` di PocketTools deve riconvertire il file nel programma originale.
4. **Riproduzione**: fai `NEW` sul pocket, poi `CLOAD` del file appena registrato.
5. Se il pocket non riconosce il segnale in riproduzione, prova l'opzione **"Inverti il segnale in
   riproduzione"**. Per i WAV registrati altrove, analizzali prima con lo script.

## Limiti e cose da verificare

- Il pinout del connettore e i livelli logici vanno **verificati sul tuo esemplare** prima di collegare.
- Il controllo *remote* del motore non è gestito: la registrazione parte e si ferma da sola in base
  al segnale.
- I WAV da riprodurre devono essere PCM (8, 16, 24 o 32 bit, mono o stereo) fino a 50 kHz. I file
  digitalizzati da cassette vere conviene ripulirli con PocketTools prima di usarli.
- Il firmware compila con Arduino-ESP32 2.0.9 e 3.1.1, ma **non è ancora stato provato su hardware reale**.

## Test sul PC

```bash
cd test && g++ -std=c++11 -I../firmware/SharpTape test_wav.cpp -o test_wav && ./test_wav
```
