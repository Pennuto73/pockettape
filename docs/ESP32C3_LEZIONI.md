# ESP32-C3 SuperMini: cosa abbiamo imparato

Raccolta delle conoscenze maturate nel progetto **RunCPM-ESP32C3** (CP/M su
ESP32-C3 SuperMini, stesso PCB di PocketTape), da riusare negli altri progetti
con la stessa base: **microSD, WiFi, display e bus SPI condiviso**. In fondo,
il capitolo 10 applica tutto questo a **PocketTape**, che soffre degli stessi
problemi di stabilità e velocità che RunCPM aveva all'inizio.

Distinzione usata in tutto il documento:

- **verificato sulla scheda**: provato sull'hardware, con log o misure;
- **verificato sul PC**: test automatici o compilazione, non sulla scheda;
- **ipotesi**: da verificare, con la prova indicata.

Documentazione completa (in inglese) nel repository RunCPM-ESP32C3:
`esp32c3/README.md` (uso e configurazione) e `esp32c3/OPEN_POINTS.md` (storia
delle prove, con le misure).

---

## Indice

1. [Scheda ESP32-C3 SuperMini](#1-scheda-esp32-c3-supermini)
2. [WiFi: connessione e stabilità](#2-wifi-connessione-e-stabilità)
3. [WiFi: velocità e memoria](#3-wifi-velocità-e-memoria)
4. [microSD](#4-microsd)
5. [Bus SPI condiviso SD + display](#5-bus-spi-condiviso-sd--display)
6. [Display](#6-display)
7. [Alimentazione e carichi](#7-alimentazione-e-carichi)
8. [Compilazione: IDE, core, librerie](#8-compilazione-ide-core-librerie)
9. [Metodo: come abbiamo trovato i problemi](#9-metodo-come-abbiamo-trovato-i-problemi)
10. [Applicazione a PocketTape](#10-applicazione-a-pockettape)

---

## 1. Scheda ESP32-C3 SuperMini

### Pin con funzioni particolari

| GPIO | Particolarità | Conseguenza pratica |
|---|---|---|
| 2 | strapping | niente che lo tenga basso all'accensione (es. pulsante del joystick premuto) |
| 8 | strapping + LED blu attivo basso | non tenerlo basso mentre si entra in download; un carico vede anche il LED e la sua resistenza verso 3V3 |
| 9 | strapping = tasto BOOT | come reset di un display: **solo impulso basso in open-drain**, mai portarlo alto attivamente |
| 20, 21 | UART0 RX/TX | usabili solo con **"USB CDC On Boot: Enabled"** (log sulla USB nativa) |
| 0, 1, 2, 3, 4 | ADC1 | joystick e ingressi analogici qui; ADC2 non c'è |
| 12-17 | flash interna | non usabili |

- Gli ingressi **non tollerano 5 V**.
- In RunCPM due task leggono ADC1 con `analogRead()` (joystick nel task del display, GPIO3 analogico dall'emulatore) senza problemi visti sulla scheda; il core 3.x usa il driver `adc_oneshot`.

### Moduli SuperMini diversi tra loro

- **Antenna**: molti SuperMini non riescono ad **autenticarsi** a piena potenza (vedi §2). *Verificato sulla scheda.*
- **Modulo "muto" in rete**: un modulo, con un indirizzo IP fisso, si associava all'AP ma non rispondeva all'ARP; con un altro modulo, stesso firmware e stessa SD, funzionava. Lo stesso modulo funziona con l'esempio SimpleWiFiServer in **DHCP**. Mai chiarito. Con un IP fisso, conviene la prenotazione DHCP sul router invece dell'IP fisso nel firmware.

### Strapping al boot, log del reset

Loggare sempre **il motivo dell'ultimo reset** all'avvio (`esp_reset_reason()`): power on, brownout, watchdog, panic. In RunCPM ha distinto subito i reset "miei" (tasto) da quelli per crash o alimentazione.

---

## 2. WiFi: connessione e stabilità

### 2.1 Potenza di trasmissione: due valori

| Fase | Potenza | Perché |
|---|---|---|
| Connessione | **8,5 dBm** | a 19,5 dBm il SuperMini non si autentica (`reason 2`, `AUTH_EXPIRE`) |
| Connesso | **19,5 dBm** | a 8,5 dBm l'AP perde i pacchetti: `MISSING_ACKS`, pause TCP di secondi |

*Verificato sulla scheda* (OPEN_POINTS 12d, 12f, 12g). Prova a potenze crescenti dopo la connessione, una sessione BENCH per valore: 11 dBm pause 0,6–1,4 s, 13 dBm fino a 10 s, 15 dBm 1,9 s, **17 e 19,5 dBm nessuna**.

Dettagli che contano:

- Impostare la potenza bassa **prima e dopo** `WiFi.begin()`: il driver è già avviato (mode, scan) e `begin()` trasmette subito.
- Rialzarla **all'evento di connessione** (`ARDUINO_EVENT_WIFI_STA_GOT_IP` o `CONNECTED`).
- **A ogni riconnessione** (anche quella automatica del driver): di nuovo bassa prima, alta dopo.

```cpp
static void txLow()  { WiFi.setTxPower(WIFI_POWER_8_5dBm); }
static void txHigh() { WiFi.setTxPower(WIFI_POWER_19_5dBm); }

txLow();
WiFi.begin(ssid, pass, channel, bssid);   // bssid scelto dallo scan, vedi 2.2
txLow();
// nell'evento GOT_IP:   WiFi.setSleep(false); txHigh();
// nell'evento DISCONNECTED: txLow();   (il driver può ricollegarsi da solo)
```

### 2.2 Più access point con lo stesso nome: scegliere il più forte

La rete di casa ha **due AP con lo stesso SSID**:

- `0C:72:74:D2:FE:91`, canale 6, circa −60/−71 dBm (quello buono);
- `7C:FF:4D:AD:D6:91`, canale 1, circa −84/−86 dBm (lontano).

`WiFi.begin(ssid, pass)` usa per default lo **scan veloce**: si ferma al **primo AP trovato** con quel nome, che può essere quello lontano. È successo davvero: primo tentativo sull'AP debole (`reason 2`, RSSI −84), sessione telnet lentissima. *Verificato sulla scheda* (12d, 12e).

Soluzione minima, due righe **prima** di `WiFi.begin()`:

```cpp
WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // tutti i canali
WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);  // il più forte
```

Soluzione completa (RunCPM, `console_telnet.h`):

- scan prima di ogni tentativo, filtrato sull'SSID;
- join al BSSID più forte (`WiFi.begin(ssid, pass, ch, bssid)`);
- un AP che fallisce viene saltato per un minuto, ma si torna su quello forte se l'alternativa è più debole di oltre 10 dB;
- roaming: se il segnale medio resta sotto −70 dBm, si cerca in background un AP più forte di almeno 8 dB;
- nel log: BSSID, canale e RSSI di ogni AP all'avvio, e quelli dell'AP scelto.

### 2.3 Altre impostazioni utili

- `WiFi.setSleep(false)` **dopo ogni connessione**: il modem sleep aggiunge oltre 100 ms per pacchetto.
- `WiFi.persistent(false)`: non scrive le credenziali nella NVS a ogni `begin()`.
- Keepalive TCP sui collegamenti lunghi (telnet), per accorgersi delle connessioni morte: `SO_KEEPALIVE`, `TCP_KEEPIDLE 30`, `TCP_KEEPINTVL 10`, `TCP_KEEPCNT 3`.
- Loggare **il motivo di ogni disconnessione** (`WiFi.disconnectReasonName()`): `AUTH_EXPIRE` / reason 2 indica potenza o AP sbagliato, `MISSING_ACKS` indica potenza troppo bassa una volta connessi.

### 2.4 Chi chiama cosa: un solo task per la rete e per la SD

In RunCPM il server HTTP gira **nello stesso task** dell'emulatore, chiamato dai punti di attesa della console (`_kbhit`, `_getch`). Così SdFat non è **mai** chiamata da due task insieme: SdFat **non è thread-safe**, e due accessi contemporanei sono la causa classica di FAT rotte. Il task telnet (priorità 2) non tocca la SD.

---

## 3. WiFi: velocità e memoria

### 3.1 Buffer di ricezione WiFi: il core ne consente 32 (circa 74 KB)

lwIP tiene ogni pacchetto ricevuto in un buffer da circa 2,3 KB **finché il programma non lo legge**: nel core Arduino `CONFIG_LWIP_L2_TO_L3_COPY` è spento. Con 32 buffer dinamici, una raffica in ingresso mentre il programma è lento a leggere (SD lenta, upload) porta via circa **74 KB di heap**.

- In RunCPM, nelle chiamate a un BBS, l'heap libero è sceso a **132 byte**, con 43 allocazioni fallite da 2312 byte. *Verificato sulla scheda.*
- **Soluzione**: inizializzare il WiFi prima del core con 16 buffer. Con ESP-IDF 5.x un secondo `esp_wifi_init()` restituisce ESP_OK e tiene il primo. Con 16 buffer il minimo è risalito a **21 296 byte** nella stessa chiamata, alla stessa velocità. *Verificato sulla scheda.*

```cpp
#include <esp_wifi.h>
#include <Network.h>
static void wifiRxBuffers(int n) {   // prima di qualsiasi WiFi.mode/begin
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(6, 0, 0)
  if (WiFiGenericClass::useStaticBuffers() || !Network.begin()) return;
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  cfg.static_tx_buf_num = 0;  cfg.dynamic_tx_buf_num = 32;
  cfg.tx_buf_type = 1;        cfg.cache_tx_buf_num = 4;
  cfg.static_rx_buf_num = 4;  cfg.dynamic_rx_buf_num = n;   // 16
  esp_wifi_init(&cfg);
#endif
}
```

- Con ESP-IDF 6 (core 4.x) il secondo init viene rifiutato e restano i 32 del core.
- Utile anche loggare heap libero, minimo e blocco più grande (`ESP.getFreeHeap()`, `getMinFreeHeap()`, `getMaxAllocHeap()`) e le allocazioni fallite (`heap_caps_register_failed_alloc_callback`).

### 3.2 Pacchetti pieni

- Telnet: buffer d'uscita grande quanto un segmento TCP (**1436 byte**), svuotato al più tardi dopo 20 ms. Pochi pacchetti grandi invece di un pacchetto per riga: meno memoria occupata nello stack quando la rete si ferma.
- Download HTTP in RunCPM: blocchi da 512 byte con `client.write()` e `setNoDelay(true)`; upload misurato circa 50 KB/s. PocketTape ha misurato i download **più veloci con Nagle attivo** (`setNoDelay(false)`): coerente, perché anche così si formano pacchetti pieni.

---

## 4. microSD

### 4.1 Libreria

**SdFat** (Bill Greiman 2.3.0, oppure "SdFat - Adafruit Fork" 2.3.103: provate entrambe), **non** la libreria `SD` del core.

- Il fork di Adafruit chiama `sdError()` quello che SdFat originale chiama `error()`. Codice che vada con entrambi:

```cpp
template <class C> static auto sdErrorClear(C *c, int) -> decltype(c->sdError(0), void()) { c->sdError(0); }
template <class C> static auto sdErrorClear(C *c, long) -> decltype(c->error(0), void()) { c->error(0); }
// uso: sdErrorClear(SD.card(), 0);
```

- Configurazione con bus condiviso:
  `SdSpiConfig(CS, SHARED_SPI | USER_SPI_BEGIN, SD_SCK_MHZ(20))`, con `SPI.begin(sck, miso, mosi, cs)` chiamato da noi.
  - `SHARED_SPI`: SdFat rilascia il bus (CS alto e `endTransaction`) dopo ogni operazione, così il display può usarlo.
- 20 MHz: stabile sul PCB. Se compaiono errori, scendere a 10 o 4 MHz.
- FAT16/FAT32. L'exFAT funziona solo con `SdFs`/`SdExFat`; RunCPM usa FAT.

### 4.2 Il CRC: senza, gli errori sui fili diventano dati sbagliati

SdFat in modo SPI ha **il CRC spento** di default (`USE_SD_CRC 0`). Un bit disturbato sui fili (20 MHz, breadboard, bus condiviso) passa senza errore. Se il bit sbagliato è nell'**indirizzo** di un comando di scrittura, la scheda scrive un settore **nel posto sbagliato**: catene di cluster rotte, oppure un file solo letto che si rovina. In RunCPM è successo a `D.COM`.

- **Attivazione**: un file `build_opt.h` nella cartella dello sketch, accanto al `.ino`, con una riga: `-DUSE_SD_CRC=2`.
  - Il core ESP32 lo passa a **tutti** i file compilati, librerie comprese (il `#define` nello sketch non basterebbe: la libreria è compilata a parte).
  - Funziona con Arduino IDE 1.8.13 e con arduino-cli; l'IDE lo mostra come una scheda in più.
- **Verifica che sia attivo davvero**: nell'ELF deve esserci la tabella della libreria:
  `riscv32-esp-elf-nm -C sketch.ino.elf | grep crctab`
- **Costo**: un CRC per settore, una frazione del tempo di trasferimento (stimato, non misurato).
- **Log degli errori**: SdFat tiene l'ultimo codice d'errore finché non lo si azzera. Va letto spesso, loggato con il testo (`printSdErrorText`) e azzerato.

| Codice | Significato | Causa tipica |
|---|---|---|
| `0x01` (CMD0), data `0xFF` | la scheda non risponde affatto, MISO sempre alto | **contatti, adattatore microSD→SD difettoso** (caso reale), scheda non SPI |
| `0x1A` | Read CRC error | fili, velocità, disturbi del bus |
| `0x21` | Write data not accepted (anche CRC in scrittura) | idem |
| `0x13` (CMD59) | la scheda rifiuta il CRC | raro |

Un errore `0x01` non dipende né dal formato né dai file: il CMD0 parte a 400 kHz, prima di qualsiasi lettura.

### 4.3 Velocità: non aprire e chiudere un file per ogni piccola scrittura

Ogni `close()` scrive il settore dati, la voce di directory e la FAT.

- RunCPM originale apriva e chiudeva il file per ogni record CP/M da 128 byte: **0,75 KB/s in scrittura**, meno di un floppy.
- Con una cache dei due ultimi file aperti, chiusi dopo 1 s senza accessi o prima di qualsiasi altra operazione sui file (directory, cancella, rinomina, HTTP): **100 KB/s in scrittura** (130 volte), **234 KB/s in lettura**. *Verificato sulla scheda* (OPEN_POINTS 12j, BENCH).
- Prezzo: togliere corrente entro quel secondo può perdere gli ultimi dati. Per questo serve un comando o un momento di "chiusura sicura" (in RunCPM: `EXIT` chiude tutto e lo dice).

### 4.4 Spegnimenti e integrità

- **File di configurazione e upload**: scrivere su un file temporaneo, poi cancellare l'originale e rinominare. Se la corrente manca a metà, all'avvio si completa la rinomina rimasta in sospeso. L'originale non resta mai mezzo scritto.
- **Catene rotte con fsck**: con il CRC attivo, se non compare nessun errore la causa è uno spegnimento o un reset durante una scrittura (crash, brownout). Se invece compaiono errori CRC, il problema è elettrico.
- `fsck.vfat -n -v` per controllare senza modificare; `f3write`/`f3read` per la salute e la capacità reale della scheda.
- Quando si toglie la scheda dal PC: smontarla (`umount`, "Espelli").
- Il card-detect dello zoccolo non è collegato sul PCB: l'estrazione a caldo non si può rilevare, si toglie solo a firmware fermo.

---

## 5. Bus SPI condiviso SD + display

- **Mutex**: `SPI.beginTransaction()` dell'Arduino-ESP32 prende un mutex, rilasciato da `endTransaction()`. Se SD (SdFat `SHARED_SPI`) e display (U8g2 HW SPI o driver proprio) mettono CS basso **dentro** la transazione, i trasferimenti non si mescolano mai, anche da task diversi.
  - Regola: `beginTransaction` → CS basso → dati → CS alto → `endTransaction`.
- **All'avvio**, prima di inizializzare la SD, il CS del display va portato **alto**, precaricando il livello prima di renderlo uscita (`gpio_set_level(pin, 1)` e poi `pinMode(OUTPUT)`), così non c'è un impulso basso. Altrimenti il display interpreta il traffico della SD come comandi.
- **Display senza CS** (ST7789 GMT130, 7 pin):
  - il suo clock **non** deve essere quello della SD;
  - il firmware instrada il clock SPI su un pin dedicato (GPIO20) **solo durante le transazioni del display**, con `pinMatrixOutDetach(SCK)` / `pinMatrixOutAttach(GPIO20, FSPICLK_OUT_IDX)`, e lo rimette su GPIO4 alla fine;
  - livello di riposo alto (modo 3).
  - *Verificato sulla scheda*, anche su PCB con un adattatore dallo zoccolo Nokia.
- **Senza display** non si tocca nessun pin del display: restano come al reset.
- **Task del display** a priorità 1, come l'emulatore. Lo schermo virtuale lo scrive l'emulatore e lo copia il task del display, sotto uno spinlock breve.

---

## 6. Display

Un solo tipo per build, scelto in un file dell'utente (`my_display.h`) che nessun aggiornamento sovrascrive; il file della scheda lo include con `__has_include`. Le impostazioni salvate (rotazione, contrasto, colori) sono **per tipo di display** in `config.ini` (`st7789.rotation = 90`, `nokia.contrast = 60`): la stessa SD va su schede con display diversi.

| Tipo | Controller | Collegamento | Note |
|---|---|---|---|
| Nokia 5110 84×48 | PCD8544 | zoccolo 8 pin: VCC GND SCE RST D/C DN SCLK LED | 4 MHz |
| 128×64 | ST7565 | come Nokia | |
| OLED 128×64 I2C | SSD1306 / SH1106 | SDA 20, SCL 21 | indirizzo 0x78/0x7A (8 bit) |
| 240×240 1,3" | ST7789 (GMT130) | GND VCC SCL SDA RES DC BLK, **senza CS** | SCL su GPIO20, GPIO4 non collegato; 27 MHz (default), 40 da provare con fili corti |
| 128×128 1,44" | ST7735S | stessi 8 pin del Nokia, stesso ordine | 15 MHz (dato di targa; 20-27 spesso va) |
| 128×128 1,44" | ILI9163C | identico all'ST7735 | se si vedono **solo bande verticali** è l'altro dei due; offset Y 0/32 a seconda del modulo |

- **Adattatore zoccolo Nokia → GMT130 ST7789**: zoccolo 1→GMT 2 (VCC), 2→1 (GND), 3→3 (SCL), 4→5 (RES), 5→6 (DC), 6→4 (SDA), **7 libero**, 8→7 (BLK).
- **Joystick** (KY-023 a 3V3, ADC1): calibrare il centro all'avvio, senza toccarlo. Con la rotazione dello schermo il joystick fisso sul PCB **non** ruota: vanno ruotati solo i comandi visivi, non gli assi.
- **Senza nessun display** il firmware compila "headless": niente joystick e pin del display liberi.

---

## 7. Alimentazione e carichi

- Il 3V3 della SuperMini viene da un **piccolo regolatore** che alimenta anche l'ESP32 (picchi WiFi di circa 300 mA) e la SD (picchi in scrittura).
  - Carichi a impulsi (altoparlante) meglio sul **5V**.
  - Sul 3V3: **elettrolitico da 220–470 µF + 100 nF** vicino al carico, poi controllare nel log reset per brownout ed errori SD.
- **Condensatori consigliati**: 10 µF + 100 nF sul 3V3 vicino allo zoccolo della SD.
- **Altoparlante 8 Ω con BC337**:
  - base 470 Ω–1 kΩ, più **10 kΩ base→GND**, che lo tiene spento al boot e durante il flash;
  - 1N4148 in parallelo all'altoparlante;
  - **niente condensatore in serie** in questo schema: senza un percorso di scarica resterebbe carico;
  - resistenza in serie, a 3V3: 68 Ω ≈ 41 mA, 33 Ω ≈ 76 mA, 15 Ω ≈ 135 mA (+10 dB). Valori calcolati.
- **Uscita costante = corrente continua** nell'altoparlante: protezione software che sfuma a zero un livello forte fermo da 50 ms.
- Errore di cablaggio successo davvero: VCC della SD collegata a GND. Dopo un errore simile, verificare scheda e modulo a parte.

---

## 8. Compilazione: IDE, core, librerie

- **Arduino IDE 1.8.13** (o arduino-cli), scheda "Nologo ESP32C3 Super Mini":
  - **USB CDC On Boot: Enabled**: GPIO20/21 liberi, log sulla USB;
  - **Partition Scheme: Huge APP** (3 MB): un firmware con WiFi + web + display supera l'1,2 MB.
- **Core** provati: 3.3.12 (ESP-IDF 5.5) e 4.0.0 (ESP-IDF 6.1). Differenze incontrate:
  - `esp_wifi_init` doppio: solo con IDF 5.x (§3.1);
  - `LEDC_LL_GET_HW()` prende 0 argomenti in 3.3.12 e 1 in 4.0.0: usare `&LEDC` direttamente;
  - callback di `gptimer`: `bool cb(gptimer_handle_t, const gptimer_alarm_event_data_t*, void*)`.
- **`build_opt.h`** nella cartella dello sketch: flag per tutte le unità, librerie comprese (§4.2).
- **I `.cpp` nella cartella dello sketch** vengono compilati tutti dall'IDE: i file solo per PC vanno racchiusi in `#ifndef ARDUINO`.
- **Verificare il binario**: le stringhe (`strings sketch.bin | grep ...`) dicono quale configurazione è entrata davvero. È così che abbiamo trovato un `#define` incluso troppo tardi (dopo il blocco che lo usava).

---

## 9. Metodo: come abbiamo trovato i problemi

- **Non andare a caso**: ogni ipotesi con la prova che la conferma o la esclude.
- **Bisezione** sul problema "scheda non raggiungibile":
  1. stesso binario, solo la differenza da escludere;
  2. SD scambiate;
  3. flash cancellata del tutto;
  4. modulo cambiato → funziona;
  5. vecchio modulo con l'esempio di base → funziona.
  Conclusione: il modulo con quella rete, non il firmware.
- **Log sempre presenti** (costano poco):
  - motivo del reset e riepilogo dell'ultimo crash (partizione coredump);
  - heap libero / minimo / blocco più grande, allocazioni fallite;
  - per il WiFi: AP, canale, RSSI, potenza, motivo di ogni disconnessione;
  - per TCP: pause oltre 200 ms, la più lunga, byte in attesa;
  - per la SD: errori della scheda con il testo e il contatore, e "CRC on" all'avvio.
- **Test sul PC** per la logica pura (parser, protocolli, emulatori audio), con file `_core.h` senza Arduino e un `_port.h` per l'hardware. Ha trovato molti errori prima del flash.

---

## 10. Applicazione a PocketTape

Analisi del codice di `firmware/SharpTape` (commit `5c4035a`), alla luce dei punti precedenti. **Nessuna modifica al codice**: sono proposte da provare quando riprendi il progetto, in ordine di probabile effetto.

### 10.1 Velocità che cambia "da un giorno all'altro": probabilmente l'AP sbagliato *(ipotesi forte)*

`config.h` annota download da **6 a 346 KB/s in giorni diversi**, stesso file e stessa posizione. `wifiSetup()` chiama `WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS)` senza BSSID e senza metodo di scan, quindi con lo scan veloce, che si ferma al primo AP trovato. La rete di casa ha due AP, uno a circa −65 dBm e uno a circa −85 dBm (§2.2): a seconda di quale risponde prima, la scheda finisce sull'uno o sull'altro. Questo spiegherebbe proprio "giorni diversi".

- **Prova**: in `dlFinish()` aggiungere al log `WiFi.BSSIDstr()` e `WiFi.channel()`. Se i download lenti sono quelli sul BSSID `7C:FF:…`, è confermato.
- **Rimedio minimo**: prima di `WiFi.begin()` in `wifiSetup()`:
  ```cpp
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  ```
- **Rimedio completo**: scan filtrato sull'SSID e `WiFi.begin(ssid, pass, ch, bssid)` sul più forte, come RunCPM. Anche `setAutoReconnect(true)` dopo la connessione può riagganciarsi all'AP debole quando la connessione cade.

### 10.2 Potenza durante la connessione *(da provare)*

`wifiSetup()` chiama `wifiApplyTxPower()` (19,5 dBm) **subito dopo** `WiFi.begin()`, quindi tenta l'autenticazione a piena potenza. Sullo stesso tipo di scheda RunCPM a 19,5 dBm non si autenticava (`reason 2`). In PocketTape il ciclo di 3 tentativi può nascondere il problema, ma allunga l'avvio.

- **Prova**: guardare nel log i motivi di disconnessione durante l'avvio (`onWifiEvent` li stampa già).
- **Rimedio**: 8,5 dBm prima e dopo `begin()`, 19,5 dBm all'evento di connessione, di nuovo 8,5 a ogni disconnessione (§2.1). Il valore annotato in `config.h` (19,5 dBm stabile) vale **da connessi**, ed è coerente con RunCPM.

### 10.3 Scrittura su SD "non affidabile con il WiFi attivo" *(ipotesi, da separare)*

Il codice aggira il problema in due modi: scrittura un settore alla volta (bug multi-settore di `sd_diskio`) e upload tramite LittleFS con copia a WiFi spento. In RunCPM, sulla stessa scheda, **SdFat a 20 MHz con WiFi a 19,5 dBm** scrive a 100 KB/s senza problemi, anche durante gli upload HTTP diretti su SD. Le cause possibili, da separare una alla volta:

1. **Libreria**: la `SD` del core (`sd_diskio`) e i suoi tempi di attesa dopo lo stop. SdFat non ha quel problema. **Prova**: passare a SdFat (`SdFat32`, `SHARED_SPI`) con `build_opt.h` e `USE_SD_CRC=2`.
2. **Fronti dei segnali**: `SD_SOFT_EDGES 1` imposta su SCK, MOSI e CS la forza d'uscita minima (`GPIO_DRIVE_CAP_0`). A 20 MHz fronti così lenti possono corrompere i bit, e senza CRC nessuno se ne accorge. **Prova**: `SD_SOFT_EDGES 0` a 20 MHz, oppure lasciarli morbidi ma a 10 MHz. Con il CRC attivo, un problema di segnale compare come errore `0x1A`/`0x21` nel log invece di dati sbagliati.
3. **Alimentazione**: i picchi di trasmissione WiFi abbassano il 3V3 mentre la SD scrive. **Prova**: 10 µF + 100 nF vicino allo zoccolo della SD, e confronto con il WiFi a 15 dBm.
4. **Adattatore o contatti**: un adattatore microSD→SD difettoso ha già dato una scheda "muta" (`0x01`, data `0xFF`).

Con SdFat + CRC + log degli errori, il primo upload diretto dice subito quale di queste è la causa.

### 10.4 Display Nokia: CS fuori dalla transazione *(piccola correzione)*

In `lcd.cpp`, `command()` porta SCE basso **prima** di `SPI.beginTransaction()` e alto **dopo** `endTransaction()`. Oggi è innocuo perché tutto gira nel `loop()`. Però `beginTransaction()` può cambiare modo e frequenza del bus mentre il display è selezionato, e se in futuro un task diverso usasse la SD, il mutex non proteggerebbe quel tratto. **Rimedio**: SCE basso subito dopo `beginTransaction()` e alto prima di `endTransaction()`, come fa già `flush` per il buffer.

### 10.5 Memoria durante gli upload *(se l'heap scende)*

Durante un upload grande, se la SD rallenta, i buffer di ricezione WiFi si accumulano (fino a circa 74 KB, §3.1). **Prova**: loggare `ESP.getMinFreeHeap()` alla fine di ogni upload. **Rimedio** se scende sotto qualche KB: `wifiRxBuffers(16)` prima di `WiFi.mode()` (solo core 3.x).

### 10.6 Diagnostica da aggiungere (costa poco)

- all'avvio: motivo dell'ultimo reset;
- a ogni connessione: BSSID, canale, RSSI, potenza;
- a fine download/upload: BSSID e heap minimo (RSSI c'è già);
- con SdFat: "CRC on" all'avvio ed errori della scheda con il contatore.

### 10.7 Cose che PocketTape fa già bene

- `setSleep(false)` dopo la connessione e all'avvio dell'access point.
- Download non bloccante (`MSG_DONTWAIT`) con Nagle attivo: pacchetti pieni, misurato più veloce.
- Motivo delle disconnessioni nel log.
- Riprova della rete di casa ogni 2 minuti dall'access point di riserva, senza disturbare chi è collegato.
- Buffer circolare da 64 KB tra la temporizzazione del nastro e la SD.
