// ============================================================================
//  PocketTape - configurazione
//  Registratore a cassette digitale per pocket computer Sharp (connettore 11 pin)
//  Scheda: ESP32-C3 (Super Mini / C3 Mini)
// ============================================================================
#pragma once

// ---------------------------------------------------------------------------
// Pin (numeri GPIO dell'ESP32-C3)
// ---------------------------------------------------------------------------
// Segnali nastro (MAI diretti: partitore/resistenza o 74HC4050/74HCT125, vedi COLLEGAMENTI.md)
#define PIN_TAPE_IN     3    // <- IN della scheda nastro  (Sharp pin 7 MT OUT / TI-74 pin 6 D3)
#define PIN_TAPE_OUT    10   // -> OUT della scheda nastro (Sharp pin 6 XIN    / TI-74 pin 3 D0)
#define TAPE_OUT_INVERTED 1  // 1 = uscita con NPN open-collector (scheda comune); 0 = collegamento diretto

// Scheda microSD (SPI), libreria SdFat (Gestore librerie: "SdFat" di Bill Greiman).
// CRC dei trasferimenti facoltativo, in build_opt.h: -DUSE_SD_CRC=0 spento, -DUSE_SD_CRC=2 acceso
// (all'avvio il log dice "CRC attivo"). La SDSC da 2 GB in uso lo rifiuta (errore 0x13, CMD59).
// build_opt.h non accetta commenti: contiene solo l'opzione.
#define PIN_SD_SCK      4
#define PIN_SD_MISO     5
#define PIN_SD_MOSI     6
#define PIN_SD_CS       7
#define SD_SPI_HZ       20000000
//#define SD_SPI_HZ       10000000   
//#define SD_SPI_HZ       4000000
#define SD_BOOT_LONG_TEST 0
#define SD_SOFT_EDGES   1        // 1 = fronti lenti su SCK/MOSI/CS; con errori CRC provare 0 (o 10 MHz)

// Pulsanti opzionali (verso GND, pull-up interno). -1 per disabilitare.
// Disattivati: i comandi arrivano dal joystick (vedi sotto).
#define PIN_BTN_PLAY    -1   // PLAY / STOP   (era GPIO0)
#define PIN_BTN_REC     -1   // REC  / STOP   (era GPIO1)

// LED di stato (sul Super Mini e' il LED blu su GPIO8, attivo basso). -1 = nessuno
#define PIN_LED         8
#define LED_ACTIVE_LOW  true

// Pulsanti SU/GIU' per scorrere i file (verso GND). Non tenerli premuti all'accensione.
#define PIN_BTN_UP      -1   // (era GPIO9)
#define PIN_BTN_DOWN    -1   // (era GPIO2)

// Joystick analogico stile PS2: alimentarlo a 3V (NON 5V). Non toccarlo all'accensione:
// all'avvio il firmware ne misura la posizione di riposo.
#define JOY_ENABLED     1
#define PIN_JOY_X       1    // VRx: sinistra/destra = schermate REC / CENTRO / PLAY
#define PIN_JOY_Y       0    // VRy: su / giu' nella lista
#define PIN_JOY_SW      2    // pressione = OK / PLAY / STOP
#define JOY_INVERT_X    1    // 1 se destra e sinistra risultano scambiate
#define JOY_INVERT_Y    0    // 1 se su e giu' risultano scambiati

// Display Nokia 5110 (PCD8544): condivide SCK (GPIO4) e MOSI (GPIO6) con la SD.
// PIN_LCD_SCE -1 = nessun display. GPIO20/21 richiedono "USB CDC On Boot: Enabled".
#define PIN_LCD_SCE     20
#define PIN_LCD_DC      21
#define PIN_LCD_RST     9        // reset a ogni avvio; pin condiviso con il tasto BOOT (open-drain)
#define LCD_SPI_HZ      4000000
#define DEFAULT_LCD_CONTRAST 55  // 0..127, regolabile dalla pagina web
#define LCD_ROTATE_180  0        // 1 = display montato capovolto (immagine ruotata di 180 gradi)

// ---------------------------------------------------------------------------
// Wi-Fi
// ---------------------------------------------------------------------------
// Nome, password e indirizzo della rete di casa sono in wifi_rete.h (modello:
// wifi_rete.example.h). Senza wifi_rete.h l'ESP32 crea il proprio access point:
// collegati a AP_SSID e apri http://192.168.4.1
#define AP_SSID         "PocketTape"
#define AP_PASS         "sharp1261"      // almeno 8 caratteri
#define MDNS_NAME       "pockettape"     // http://pockettape.local
// Potenza di trasmissione Wi-Fi in due fasi (vedi docs/ESP32C3_LEZIONI.md):
// - durante la connessione bassa: a piena potenza il SuperMini spesso non si autentica
//   (motivo 2, AUTH_EXPIRE);
// - da connessi alta: piu' bassa l'AP perde i pacchetti (MISSING_ACKS, pause TCP).
// Valori: WIFI_POWER_19_5dBm, 17dBm, 15dBm, 13dBm, 11dBm, 8_5dBm
#define WIFI_TX_POWER          WIFI_POWER_19_5dBm   // da connessi (e access point di riserva)
#define WIFI_TX_POWER_CONNECT  WIFI_POWER_8_5dBm    // durante la connessione
#define WIFI_RX_BUFFERS 16      // buffer di ricezione Wi-Fi (core: 32); 0 = valore del core
#define WIFI_NO_11N     0       // 1 = solo 802.11b/g (prova contro i blocchi del flusso dati)

// ---------------------------------------------------------------------------
// Nastro
// ---------------------------------------------------------------------------
#define REC_SAMPLE_RATE     44100   // Hz, file WAV 8 bit mono
#define REC_SILENCE_STOP_S  5       // stop dopo N s con la linea ferma al livello di riposo
#define REC_HOLD_STOP_S     60      // stop di sicurezza dopo N s con la linea ferma fuori riposo (TI-74)
#define REC_MIN_EDGES       100     // lo stop per silenzio vale solo dopo N fronti (PC-E500: impulso iniziale isolato)
#define REC_PREROLL_MS      300     // silenzio messo all'inizio del file
#define REC_ARM_TIMEOUT_S   180     // annulla se il segnale non arriva entro N s
#define PLAY_MAX_RATE       50000   // frequenza massima dei WAV riproducibili
#define WAV_LEVEL_LOW       0x40    // valori PCM scritti nel WAV
#define WAV_LEVEL_HIGH      0xC0
#define SLICER_HYSTERESIS   3000    // isteresi (su scala 16 bit) per WAV "analogici"

// Default delle impostazioni modificabili dalla pagina web
#define DEFAULT_WIFI_OFF_DURING_TAPE  false   // true = spegne il Wi-Fi durante PLAY/REC (meno jitter)
#define DEFAULT_INVERT_IN             false
#define DEFAULT_INVERT_OUT            false
