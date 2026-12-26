// Logica principale di PocketTape (vedi SharpTape.ino)
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <SPI.h>
#include <SD.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <vector>
#include <algorithm>
#include "esp_wifi.h"
#include <errno.h>
#include "lwip/sockets.h"
#include "driver/gpio.h"
#include <string.h>

#include "config.h"
// Dati della rete di casa: file separato, non incluso nel progetto
#if __has_include("wifi_rete.h")
#include "wifi_rete.h"
#define WIFI_RETE_PRESENTE 1
#else
#define WIFI_RETE_PRESENTE 0
#endif
#ifndef WIFI_STA_SSID
#define WIFI_STA_SSID ""
#endif
#ifndef WIFI_STA_PASS
#define WIFI_STA_PASS ""
#endif
#ifndef WIFI_STATIC_IP
#define WIFI_STATIC_IP ""
#endif
#ifndef WIFI_GATEWAY
#define WIFI_GATEWAY "192.168.1.1"
#endif
#ifndef WIFI_SUBNET
#define WIFI_SUBNET "255.255.255.0"
#endif
#ifndef WIFI_DNS
#define WIFI_DNS WIFI_GATEWAY
#endif
// Valori predefiniti per le voci aggiunte dopo: un config.h vecchio resta valido
#ifndef REC_MIN_EDGES
#define REC_MIN_EDGES 100      // fronti minimi prima che valga lo stop per silenzio (PC-E500)
#endif
#ifndef REC_HOLD_STOP_S
#define REC_HOLD_STOP_S 60     // stop di sicurezza se la linea resta ferma lontano dal riposo
#endif
#ifndef SD_SOFT_EDGES
#define SD_SOFT_EDGES 1
#endif
#ifndef SD_MISO_PULLUP
#define SD_MISO_PULLUP 1
#endif
#ifndef WIFI_NO_11N
#define WIFI_NO_11N 0          // 1 = rete di casa solo in 802.11b/g (prova contro i blocchi del flusso)
#endif
#ifndef WIFI_TX_POWER
#define WIFI_TX_POWER WIFI_POWER_19_5dBm
#endif
#ifndef TAPE_OUT_INVERTED
#define TAPE_OUT_INVERTED 0   // 1 = uscita nastro attraverso un NPN open-collector (scheda comune)
#endif
#ifndef SD_BOOT_LONG_TEST
#define SD_BOOT_LONG_TEST 0
#endif
#ifndef UPLOAD_DIRECT
#define UPLOAD_DIRECT 0   // 1 = caricamento web scritto direttamente su SD
#endif
// Display Nokia 5110 e pulsanti SU/GIU' (se config.h non li definisce)
#ifndef PIN_LCD_SCE
#define PIN_LCD_SCE 20
#endif
#ifndef PIN_LCD_DC
#define PIN_LCD_DC 21
#endif
#ifndef PIN_LCD_RST
#define PIN_LCD_RST -1
#endif
#ifndef LCD_SPI_HZ
#define LCD_SPI_HZ 4000000
#endif
#ifndef DEFAULT_LCD_CONTRAST
#define DEFAULT_LCD_CONTRAST 55
#endif
#ifndef LCD_ROTATE_180
#define LCD_ROTATE_180 0
#endif
#ifndef LCD_BIAS
#define LCD_BIAS 4           // 0..7, insieme al contrasto regola la tensione del display
#endif
#ifndef PIN_BTN_UP
#define PIN_BTN_UP 9
#endif
#ifndef PIN_BTN_DOWN
#define PIN_BTN_DOWN 2
#endif
// Joystick analogico stile PS2 (alimentato a 3V): sostituisce i 4 pulsanti
#ifndef JOY_ENABLED
#define JOY_ENABLED 0
#endif
#ifndef PIN_JOY_X
#define PIN_JOY_X 0          // VRx: destra = REC
#endif
#ifndef PIN_JOY_Y
#define PIN_JOY_Y 1          // VRy: su / giu'
#endif
#ifndef PIN_JOY_SW
#define PIN_JOY_SW 2         // pressione = OK / PLAY
#endif
#ifndef JOY_INVERT_X
#define JOY_INVERT_X 0
#endif
#ifndef JOY_INVERT_Y
#define JOY_INVERT_Y 0
#endif
#ifndef JOY_THRESHOLD
#define JOY_THRESHOLD 1000   // scostamento dal centro (su 4095) per "premuto"
#endif
#ifndef JOY_RELEASE
#define JOY_RELEASE 800      // sotto questo scostamento torna "rilasciato" (il ritorno al centro e' impreciso)
#endif
#if JOY_ENABLED
#if PIN_BTN_PLAY == PIN_JOY_X || PIN_BTN_PLAY == PIN_JOY_Y || PIN_BTN_PLAY == PIN_JOY_SW || \
    PIN_BTN_REC == PIN_JOY_X || PIN_BTN_REC == PIN_JOY_Y || PIN_BTN_REC == PIN_JOY_SW ||   \
    PIN_BTN_UP == PIN_JOY_X || PIN_BTN_UP == PIN_JOY_Y || PIN_BTN_UP == PIN_JOY_SW ||      \
    PIN_BTN_DOWN == PIN_JOY_X || PIN_BTN_DOWN == PIN_JOY_Y || PIN_BTN_DOWN == PIN_JOY_SW
#error "Joystick e pulsanti usano gli stessi GPIO: in config.h metti a -1 i PIN_BTN_* che non usi"
#endif
#endif

// GPIO20/21 sono la seriale UART0: liberi solo se la seriale passa dall'USB
#if (PIN_LCD_SCE == 20 || PIN_LCD_SCE == 21 || PIN_LCD_DC == 20 || PIN_LCD_DC == 21) && !ARDUINO_USB_CDC_ON_BOOT
#error "Il display usa GPIO20/21: in Strumenti imposta 'USB CDC On Boot: Enabled'"
#endif
#include "wav.h"
#include "tape.h"
#include "webpage.h"
#include "lcd.h"

// Diagnosi dei campioni persi: segna l'attivita' in corso (vedi tape::setActivity)
static inline void lcdFlush() { tape::setActivity(2); lcd::flush(); tape::setActivity(0); }

static String gapReport(const tape::Stats& st) {
  char b[200];
  snprintf(b, sizeof b,
           "Campioni persi: %u gruppi, circa %u campioni, ritardo max %u us "
           "[scrittura SD %u, display %u, web %u, lettura SD %u, altro %u]",
           (unsigned)st.gaps, (unsigned)st.gapLost, (unsigned)st.gapMaxUs, (unsigned)st.gapByAct[1],
           (unsigned)st.gapByAct[2], (unsigned)st.gapByAct[3], (unsigned)st.gapByAct[4],
           (unsigned)(st.gapByAct[0] + st.gapByAct[5]));
  return String(b);
}

WebServer server(80);
Preferences prefs;

struct Settings {
  bool wifiOff;   // spegni il Wi-Fi durante PLAY/REC (temporizzazione piu' pulita)
  bool invIn;     // inverti il segnale registrato
  bool invOut;    // inverti il segnale riprodotto
  uint8_t lcdContrast;
  bool joyInvX;   // joystick: destra/sinistra scambiate
  bool joyInvY;   // joystick: su/giu' scambiati
} settings;

enum class State { Idle, RecArmed, Recording, Playing };
static State state = State::Idle;

// Schermate scelte con il joystick (destra/sinistra): [REC] <-> [CENTRO] <-> [PLAY]
enum { PAGE_REC = 0, PAGE_HOME = 1, PAGE_PLAY = 2 };
static int page = JOY_ENABLED ? PAGE_HOME : PAGE_PLAY;

enum class Cmd { None, Play, Rec, Stop };
static Cmd pendingCmd = Cmd::None;
static String pendingFile;

static bool sdOk = false;
static bool wifiSuspended = false;
static String lastMsg = "Pronto";
static String selectedFile;

// File corrente
static File curFile;
static String curName;
static WavInfo curWav;
static uint32_t playBytesLeft = 0;
static uint32_t recDataBytes = 0;
static bool prerollDone = false;
static uint32_t opStartMs = 0;
static WavSlicer slicer(SLICER_HYSTERESIS);

// Caricamento via web (vedi handleUploadData / copyStagedToSd)
static const char* STAGE_PATH = "/upload.tmp";
static bool flashOk = false;
static bool copyPending = false;
static String copyName;
static uint32_t copySize = 0;
static uint32_t flashFree();
static uint32_t uploadMax();

// Display (definite piu' avanti)
static void uiSetNote(const String& n);
static void setPage(int p);
static void scanFiles();
static void updateRecInfo();
static void uiBusy(const char* line1, const String& line2);

static uint8_t ioBuf[2048];
static uint8_t lvBuf[2048];

// ---------------------------------------------------------------------------
// Utilita'
// ---------------------------------------------------------------------------
static bool isWavName(const String& n) {
  String l = n;
  l.toLowerCase();
  return l.endsWith(".wav");
}

// Nome file sicuro: niente percorsi, solo caratteri semplici, estensione .wav
static String sanitizeName(String n) {
  int p = max(n.lastIndexOf('/'), n.lastIndexOf('\\'));
  if (p >= 0) n = n.substring(p + 1);
  String out;
  for (size_t i = 0; i < n.length() && out.length() < 60; i++) {
    char c = n[i];
    bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-';
    out += ok ? c : '_';
  }
  if (out.length() == 0 || out[0] == '.' || !isWavName(out)) return String();
  return out;
}

// Nome gia' presente sulla SD: rifiuta solo cio' che potrebbe uscire dalla radice
static bool validExistingName(const String& n) {
  return n.length() > 0 && n.length() < 120 && n.indexOf('/') < 0 && n.indexOf('\\') < 0 &&
         n[0] != '.';
}

static String jsonEscape(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += c;
  }
  return o;
}

static void setLed(bool on) {
  if (PIN_LED < 0) return;
  digitalWrite(PIN_LED, (on ^ LED_ACTIVE_LOW) ? HIGH : LOW);
}

static void updateLed() {
  uint32_t t = millis();
  switch (state) {
    case State::Idle:      setLed((t % 3000) < 40); break;        // battito
    case State::RecArmed:  setLed((t % 250) < 125); break;        // lampeggio veloce
    case State::Recording: setLed(true); break;                   // fisso
    case State::Playing:   setLed((t % 1000) < 500); break;       // lampeggio lento
  }
}

// ---------------------------------------------------------------------------
// Wi-Fi
// ---------------------------------------------------------------------------
static void wifiApplyTxPower() {
  WiFi.setTxPower(WIFI_TX_POWER);
  Serial.printf("Wi-Fi: potenza di trasmissione %.2f dBm\n", WiFi.getTxPower() / 4.0f);
}

// force = true: spegne il Wi-Fi anche se l'impostazione "spegni durante PLAY/REC" e' disattivata
static void wifiSetup();

static void wifiSuspend(bool force = false) {
  if ((!settings.wifiOff && !force) || wifiSuspended) return;
  delay(300);  // lascia partire la risposta HTTP
  MDNS.end();
  WiFi.mode(WIFI_OFF);   // spegnimento tramite la libreria Arduino, che resta allineata
  wifiSuspended = true;
  Serial.println("Wi-Fi: sospeso");
}

// Riaccensione: stessa procedura dell'avvio (rete di casa o access point, IP, potenza, mDNS)
static void wifiResume() {
  if (!wifiSuspended) return;
  wifiSuspended = false;
  Serial.println("Wi-Fi: ripristino");
  uiBusy("Riconnessione", "Wi-Fi");
  wifiSetup();
}

// Motivo delle disconnessioni dalla rete di casa (lo comunica il router)
static bool apFallback = false;          // access point di riserva attivo
static uint32_t lastStaRetry = 0;

static volatile bool staFailed = false;   // il tentativo in corso e' fallito (evento del driver)

static void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    staFailed = true;
    uint8_t r = info.wifi_sta_disconnected.reason;
    Serial.printf("Wi-Fi: rete di casa non collegata, motivo %u (%s), segnale %d dBm\n", r,
                  WiFi.disconnectReasonName((wifi_err_reason_t)r), info.wifi_sta_disconnected.rssi);
  }
}

static bool staConfigure() {
  if (strlen(WIFI_STATIC_IP) == 0) return true;
  IPAddress ip, gw, mask, dns;
  if (ip.fromString(WIFI_STATIC_IP) && gw.fromString(WIFI_GATEWAY) && mask.fromString(WIFI_SUBNET) &&
      dns.fromString(WIFI_DNS)) {
    WiFi.config(ip, gw, mask, dns);
    return true;
  }
  Serial.println("Indirizzo fisso non valido: uso DHCP");
  return false;
}

// Scansione della rete di casa: elenca nel log tutti gli access point con lo stesso nome e
// restituisce il piu' forte. La rete puo' avere piu' AP con lo stesso SSID (es. uno vicino e
// uno lontano): WiFi.begin(ssid, pass) da solo si aggancia al primo che risponde.
static bool staFindBest(uint8_t bssid[6], int32_t& channel, int32_t& rssi) {
  int n = WiFi.scanNetworks(false, false, false, 300);
  bool found = false;
  int count = 0;
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) != WIFI_STA_SSID) continue;
    count++;
    Serial.printf("Wi-Fi: AP \"%s\" %s canale %ld segnale %ld dBm\n", WIFI_STA_SSID,
                  WiFi.BSSIDstr(i).c_str(), (long)WiFi.channel(i), (long)WiFi.RSSI(i));
    if (!found || WiFi.RSSI(i) > rssi) {
      found = true;
      rssi = WiFi.RSSI(i);
      channel = WiFi.channel(i);
      memcpy(bssid, WiFi.BSSID(i), 6);
    }
  }
  if (count == 0) Serial.printf("Wi-Fi: nessun AP \"%s\" trovato nella scansione\n", WIFI_STA_SSID);
  WiFi.scanDelete();
  return found;
}

static String bssidText(const uint8_t* b) {
  char t[18];
  snprintf(t, sizeof t, "%02X:%02X:%02X:%02X:%02X:%02X", b[0], b[1], b[2], b[3], b[4], b[5]);
  return String(t);
}

// Collegamento: fino a "attempts" tentativi da 10 s alla rete di casa; se falliscono
// parte l'access point di riserva (e il loop riprova la rete di casa ogni 2 minuti).
static void wifiSetup(int attempts) {
  static bool eventsRegistered = false;
  if (!eventsRegistered) {
    WiFi.onEvent(onWifiEvent);
    eventsRegistered = true;
  }
  bool connected = false;
  Serial.println(WIFI_RETE_PRESENTE ? "Rete: dati da wifi_rete.h"
                                    : "Rete: wifi_rete.h assente, uso l'access point");
  if (strlen(WIFI_STA_SSID) > 0) {
    WiFi.persistent(false);   // non riscrive le credenziali nella memoria interna a ogni begin()
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    // Anche le riconnessioni automatiche del driver: tutti i canali, AP piu' forte
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
#if WIFI_NO_11N
    esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G);
    Serial.println("Wi-Fi: solo 802.11b/g (WIFI_NO_11N)");
#endif
    // Durante i tentativi la riconnessione automatica del driver resta spenta: altrimenti
    // il driver sta gia' ritentando quando chiamiamo WiFi.begin() e la nuova configurazione
    // viene rifiutata ("sta is connecting, cannot set config").
    WiFi.setAutoReconnect(false);
    // Tempo totale: attempts x 10 s. Ogni volta che il router rifiuta o non risponde
    // (evento di disconnessione) si riprova subito, invece di aspettare la fine dei 10 s.
    uint32_t deadline = millis() + (uint32_t)attempts * 10000;
    int tries = 0;
    while (!connected && (int32_t)(deadline - millis()) > 0) {
      tries++;
      WiFi.disconnect();
      for (int i = 0; i < 20 && WiFi.status() == WL_CONNECTED; i++) delay(50);
      delay(200);
      staConfigure();
      uint8_t bssid[6];
      int32_t ch = 0, rssi = -127;
      bool best = staFindBest(bssid, ch, rssi);
      staFailed = false;
      if (best) WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS, ch, bssid);
      else WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);
      wifiApplyTxPower();
      if (best)
        Serial.printf("Connessione a %s, AP %s canale %ld (%ld dBm) (tentativo %d)", WIFI_STA_SSID,
                      bssidText(bssid).c_str(), (long)ch, (long)rssi, tries);
      else
        Serial.printf("Connessione a %s (tentativo %d)", WIFI_STA_SSID, tries);
      uint32_t t0 = millis();
      while (WiFi.status() != WL_CONNECTED && !staFailed && millis() - t0 < 10000 &&
             (int32_t)(deadline - millis()) > 0) {
        delay(100);
        if ((millis() - t0) % 1000 < 100) Serial.print('.');
      }
      Serial.println();
      connected = WiFi.status() == WL_CONNECTED;
      if (!connected && staFailed) delay(500);   // breve pausa prima del tentativo successivo
    }
    if (connected) WiFi.setAutoReconnect(true);   // collegato: se cade, il driver si ricollega
  }
  if (connected) {
    apFallback = false;
    Serial.printf("Connesso, IP: %s, AP %s canale %d, segnale %d dBm, potenza %.1f dBm, heap libero %u\n",
                  WiFi.localIP().toString().c_str(), WiFi.BSSIDstr().c_str(), (int)WiFi.channel(),
                  WiFi.RSSI(), WiFi.getTxPower() / 4.0f, (unsigned)ESP.getFreeHeap());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    // Con l'indirizzo fisso, anche l'access point usa lo stesso indirizzo (es. 192.168.2.155):
    // la pagina resta allo stesso indirizzo e i dispositivi ricevono un indirizzo della stessa
    // sottorete dal DHCP dell'ESP32.
    if (strlen(WIFI_STATIC_IP) > 0) {
      IPAddress ip, mask;
      if (ip.fromString(WIFI_STATIC_IP) && mask.fromString(WIFI_SUBNET)) WiFi.softAPConfig(ip, ip, mask);
    }
    wifiApplyTxPower();
    apFallback = strlen(WIFI_STA_SSID) > 0;
    lastStaRetry = millis();
    Serial.printf("Access point \"%s\", IP: %s%s\n", AP_SSID, WiFi.softAPIP().toString().c_str(),
                  apFallback ? " (riprovo la rete di casa ogni 2 minuti)" : "");
  }
  WiFi.setSleep(false);
  MDNS.end();
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", 80);
}

static void wifiSetup() { wifiSetup(3); }

// Access point di riserva: ogni 2 minuti, se nessuno vi e' collegato, riprova la rete di casa
static void wifiRetryService() {
  if (!apFallback || wifiSuspended || state != State::Idle) return;
  if (millis() - lastStaRetry < 120000) return;
  lastStaRetry = millis();
  if (WiFi.softAPgetStationNum() > 0) return;   // qualcuno usa l'access point: non disturbare
  Serial.println("Wi-Fi: nuovo tentativo con la rete di casa");
  uiBusy("Connessione", "Wi-Fi");
  wifiSetup(1);
}

// ---------------------------------------------------------------------------
// SD
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Scrittura sulla SD un settore (512 byte) alla volta.
// Il driver SD di Arduino-ESP32 (sd_diskio.cpp), nelle scritture di piu' settori
// insieme, dopo il comando di stop interroga subito la scheda senza attendere
// che abbia iniziato a lavorare: a seconda dei tempi (Wi-Fi, interruzioni,
// frequenza SPI) la scheda non risponde ("no token received") o risponde in modo
// errato ("token error [13]") e la scrittura fallisce. Con un settore alla volta
// il driver usa il percorso che attende correttamente.
// ---------------------------------------------------------------------------
static const size_t SD_CHUNK = 512;

static File sdOpenWrite(const String& path) {
  File f = SD.open(path, FILE_WRITE);
  if (f) f.setBufferSize(SD_CHUNK);   // il buffer non deve accumulare piu' settori
  return f;
}

static size_t sdWrite(File& f, const uint8_t* data, size_t len) {
  size_t done = 0;
  while (done < len) {
    size_t k = len - done;
    if (k > SD_CHUNK) k = SD_CHUNK;
    tape::setActivity(1);
    size_t w = f.write(data + done, k);
    tape::setActivity(0);
    done += w;
    if (w != k) break;
  }
  return done;
}

// Diagnostica: tipo di scheda, spazio, prova di scrittura/rilettura/cancellazione.
// Il risultato compare sul monitor seriale.
static void sdReport() {
  const char* t;
  switch (SD.cardType()) {
    case CARD_NONE: t = "nessuna"; break;
    case CARD_MMC:  t = "MMC"; break;
    case CARD_SD:   t = "SDSC (fino a 2 GB)"; break;
    case CARD_SDHC: t = "SDHC/SDXC"; break;
    default:        t = "sconosciuto"; break;
  }
  Serial.printf("SD: tipo %s, scheda %llu MB, filesystem %llu MB, usati %llu MB, SPI %u Hz\n", t,
                (unsigned long long)(SD.cardSize() >> 20), (unsigned long long)(SD.totalBytes() >> 20),
                (unsigned long long)(SD.usedBytes() >> 20), (unsigned)SD_SPI_HZ);

  const char* path = "/_sdtest.tmp";
  static uint8_t buf[512];
  for (size_t i = 0; i < sizeof buf; i++) buf[i] = (uint8_t)(i * 7 + 3);

  errno = 0;
  File f = sdOpenWrite(path);
  if (!f) {
    Serial.printf("SD test: creazione file FALLITA (errno %d: %s)\n", errno, strerror(errno));
    return;
  }
  size_t tot = 0;
  for (int k = 0; k < 8; k++) {
    errno = 0;
    size_t w = f.write(buf, sizeof buf);
    tot += w;
    if (w != sizeof buf) {
      Serial.printf("SD test: scrittura FALLITA al blocco %d: scritti %u di %u byte (errno %d: %s)\n",
                    k, (unsigned)w, (unsigned)sizeof buf, errno, strerror(errno));
      break;
    }
  }
  f.close();

  f = SD.open(path, FILE_READ);
  if (!f) {
    Serial.printf("SD test: riapertura FALLITA (errno %d: %s)\n", errno, strerror(errno));
  } else {
    size_t size = f.size(), bad = 0, got = 0;
    uint8_t rb[512];
    while (true) {
      size_t r = f.read(rb, sizeof rb);
      if (r == 0) break;
      for (size_t i = 0; i < r; i++) if (rb[i] != buf[(got + i) % sizeof buf]) bad++;
      got += r;
    }
    f.close();
    if (tot == 4096 && size == 4096 && got == 4096 && bad == 0)
      Serial.println("SD test: scrittura e rilettura OK (4096 byte)");
    else
      Serial.printf("SD test: ERRORE scritti %u, dimensione %u, letti %u, byte diversi %u\n",
                    (unsigned)tot, (unsigned)size, (unsigned)got, (unsigned)bad);
  }
  errno = 0;
  bool rm = SD.remove(path);
  Serial.printf("SD test: cancellazione %s\n", rm ? "OK" : "FALLITA");
}

// Prova di scrittura lunga: scrive "bytes" byte in blocchi da 512, li rilegge e
// confronta. Stampa dove si ferma in caso di errore e la velocita' ottenuta.
__attribute__((unused)) static void sdLongTest(uint32_t bytes, const char* label) {
  const char* path = "/_sdlong.tmp";
  static uint8_t buf[512];
  Serial.printf("SD prova lunga (%s): scrittura di %u KB...\n", label, (unsigned)(bytes / 1024));
  errno = 0;
  File f = sdOpenWrite(path);
  if (!f) {
    Serial.printf("SD prova lunga (%s): creazione FALLITA (errno %d: %s)\n", label, errno, strerror(errno));
    return;
  }
  uint32_t t0 = millis(), written = 0;
  bool ok = true;
  while (written < bytes) {
    for (size_t i = 0; i < sizeof buf; i++) buf[i] = (uint8_t)((written + i) * 31 + 7);
    errno = 0;
    size_t w = f.write(buf, sizeof buf);
    if (w != sizeof buf) {
      int e = errno;
      Serial.printf("SD prova lunga (%s): scrittura FALLITA dopo %u byte (errno %d: %s)\n", label,
                    (unsigned)written, e, strerror(e));
      ok = false;
      break;
    }
    written += w;
  }
  f.close();
  uint32_t dt = millis() - t0;
  if (ok) {
    Serial.printf("SD prova lunga (%s): scritti %u byte in %u ms (%u KB/s)\n", label, (unsigned)written,
                  (unsigned)dt, (unsigned)(dt ? written / dt : 0));
    f = SD.open(path, FILE_READ);
    uint32_t got = 0, bad = 0;
    if (f) {
      size_t r;
      while ((r = f.read(buf, sizeof buf)) > 0) {
        for (size_t i = 0; i < r; i++) if (buf[i] != (uint8_t)((got + i) * 31 + 7)) bad++;
        got += r;
      }
      f.close();
    }
    Serial.printf("SD prova lunga (%s): riletti %u byte, diversi %u -> %s\n", label, (unsigned)got,
                  (unsigned)bad, (got == written && bad == 0) ? "OK" : "ERRORE");
  }
  SD.remove(path);
}

// Segnali SPI piu' "morbidi": fronti lenti su SCK/MOSI/CS (meno oscillazioni su
// fili lunghi) e pull-up su MISO (la SD lascia la linea flottante prima di rispondere).
static void sdTunePins() {
#if SD_SOFT_EDGES
  gpio_set_drive_capability((gpio_num_t)PIN_SD_SCK, GPIO_DRIVE_CAP_0);
  gpio_set_drive_capability((gpio_num_t)PIN_SD_MOSI, GPIO_DRIVE_CAP_0);
  gpio_set_drive_capability((gpio_num_t)PIN_SD_CS, GPIO_DRIVE_CAP_0);
#endif
#if SD_MISO_PULLUP
  gpio_pullup_en((gpio_num_t)PIN_SD_MISO);
#endif
}

static bool sdSetup() {
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  sdTunePins();
  sdOk = SD.begin(PIN_SD_CS, SPI, SD_SPI_HZ);
  sdTunePins();   // SD.begin riconfigura il pin CS: riapplica
  Serial.printf("SD: fronti morbidi %s, pull-up MISO %s\n", SD_SOFT_EDGES ? "si" : "no",
                SD_MISO_PULLUP ? "si" : "no");
  Serial.println(sdOk ? "SD pronta" : "SD non trovata");
  if (sdOk) sdReport();
  return sdOk;
}

static String nextRecName() {
  char n[20];
  for (int i = 1; i < 10000; i++) {
    snprintf(n, sizeof n, "/REC_%04d.WAV", i);
    if (!SD.exists(n)) return String(n + 1);
  }
  return String("REC_9999.WAV");
}

static String firstWav() {
  File root = SD.open("/");
  if (!root) return String();
  String best;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String n = f.name();
    int p = n.lastIndexOf('/');
    if (p >= 0) n = n.substring(p + 1);
    if (!f.isDirectory() && isWavName(n) && (best.length() == 0 || n < best)) best = n;
    f.close();
  }
  return best;
}

// ---------------------------------------------------------------------------
// Riproduzione
// ---------------------------------------------------------------------------
// Legge un blocco dal WAV, lo converte in livelli 0/1 e lo mette nel buffer.
// Ritorna false quando il file e' finito.
static bool playFillOnce() {
  if (playBytesLeft == 0) return false;
  const uint16_t ba = curWav.blockAlign;
  size_t maxBytes = sizeof(ioBuf) - (sizeof(ioBuf) % ba);
  if (tape::ringFree() < maxBytes / ba) return true;  // buffer pieno, riprova dopo
  size_t want = min((size_t)playBytesLeft, maxBytes);
  tape::setActivity(4);
  size_t got = curFile.read(ioBuf, want);
  tape::setActivity(0);
  got -= got % ba;
  if (got == 0) { playBytesLeft = 0; return false; }
  size_t frames = got / ba;
  for (size_t i = 0; i < frames; i++) lvBuf[i] = slicer.feed(wavSample(ioBuf + i * ba, curWav.bits));
  tape::ringWrite(lvBuf, frames);
  playBytesLeft -= got;
  return playBytesLeft > 0;
}

// ---------------------------------------------------------------------------
// Download non bloccante: la risposta parte dal gestore web, poi il file viene inviato a
// pezzi dal loop (dlService) con invii che non aspettano mai. Display, joystick e pagina
// web restano attivi anche con un collegamento lento. Un download alla volta.
// ---------------------------------------------------------------------------
static struct {
  bool active = false;
  NetworkClient client;
  File file;
  String name;
  size_t size = 0, sent = 0, bufLen = 0, bufOff = 0;
  uint32_t t0 = 0, lastProgress = 0, tRead = 0;
  // diagnosi delle pause (nessun byte accettato dal collegamento per oltre 300 ms)
  uint32_t calls = 0, stalls = 0, stallMs = 0, maxStall = 0, webMs = 0, webMax = 0, webInStall = 0;
} dl;
static uint8_t dlBuf[4096];
static void dlAbort(const char* why);

static bool startPlay(const String& name) {
  if (!sdOk) { lastMsg = "Errore: SD non disponibile"; return false; }
  dlAbort("avvio di PLAY");
  if (!validExistingName(name)) { lastMsg = "Errore: nome file non valido"; return false; }
  curFile = SD.open("/" + name, FILE_READ);
  if (!curFile) { lastMsg = "Errore: impossibile aprire " + name; return false; }
  if (!wavParse(curFile, curWav)) {
    curFile.close();
    lastMsg = "Errore: " + name + " non e' un WAV PCM valido";
    return false;
  }
  if (curWav.sampleRate > PLAY_MAX_RATE) {
    curFile.close();
    lastMsg = "Errore: frequenza " + String(curWav.sampleRate) + " Hz troppo alta (max " +
              String(PLAY_MAX_RATE) + ", converti a 44100 Hz)";
    return false;
  }
  curFile.seek(curWav.dataOffset);
  playBytesLeft = curWav.dataSize;
  slicer = WavSlicer(SLICER_HYSTERESIS);
  curName = name;
  selectedFile = name;
  prefs.putString("sel", name);

  tape::ringReset();
  while (playBytesLeft > 0 && tape::ringFree() >= sizeof(ioBuf)) playFillOnce();

  wifiSuspend();
  if (!tape::startPlay(curWav.sampleRate)) {
    curFile.close();
    wifiResume();
    lastMsg = "Errore: timer non disponibile";
    return false;
  }
  if (playBytesLeft == 0) tape::setEof();
  state = State::Playing;
  page = PAGE_PLAY;
  opStartMs = millis();
  lastMsg = "Riproduzione di " + name;
  Serial.println(lastMsg);
  return true;
}

static void finishPlay(bool aborted) {
  tape::Stats st = tape::stats();
  tape::stop();
  curFile.close();
  state = State::Idle;
  wifiResume();
  char b[240];
  snprintf(b, sizeof b,
           "%s %s (%.1f s). Underrun: %u, jitter max: %u us, freq. reale: %.0f Hz",
           aborted ? "Riproduzione interrotta:" : "Riproduzione completata:", curName.c_str(),
           st.samples / (float)curWav.sampleRate, (unsigned)st.underruns,
           (unsigned)st.maxJitterUs, st.effectiveRate);
  lastMsg = String(b) + ". " + gapReport(st);
  uiSetNote(aborted ? "PLAY fermato" : "PLAY finito");
  Serial.println(lastMsg);
}

static void servicePlay() {
  for (int i = 0; i < 8; i++) {
    if (!playFillOnce()) { tape::setEof(); break; }
  }
  if (tape::stats().done) finishPlay(false);
}

// ---------------------------------------------------------------------------
// Registrazione
// ---------------------------------------------------------------------------
static bool startRec() {
  if (!sdOk) { lastMsg = "Errore: SD non disponibile"; return false; }
  dlAbort("avvio di REC");
  curName = nextRecName();
  curFile = sdOpenWrite("/" + curName);
  if (!curFile) { lastMsg = "Errore: impossibile creare " + curName; return false; }
  uint8_t h[44];
  wavMakeHeader(h, REC_SAMPLE_RATE, 0);
  curFile.write(h, sizeof h);
  recDataBytes = 0;
  prerollDone = false;

  wifiSuspend();
  if (!tape::startRecord(REC_SAMPLE_RATE)) {
    curFile.close();
    SD.remove("/" + curName);
    wifiResume();
    lastMsg = "Errore: timer non disponibile";
    return false;
  }
  state = State::RecArmed;
  page = PAGE_REC;
  opStartMs = millis();
  lastMsg = "In attesa del segnale: avvia il salvataggio sul pocket";
  Serial.println(lastMsg);
  return true;
}

static void recWriteLevels(size_t n) {
  for (size_t i = 0; i < n; i++) lvBuf[i] = lvBuf[i] ? WAV_LEVEL_HIGH : WAV_LEVEL_LOW;
  sdWrite(curFile, lvBuf, n);
  recDataBytes += n;
}

static void recDrain() {
  if (!prerollDone) {
    uint8_t lvl = tape::stats().preLevel ? WAV_LEVEL_HIGH : WAV_LEVEL_LOW;
    uint32_t n = (uint32_t)REC_SAMPLE_RATE * REC_PREROLL_MS / 1000;
    memset(lvBuf, lvl, sizeof lvBuf);
    while (n > 0) {
      size_t k = min((size_t)n, sizeof lvBuf);
      sdWrite(curFile, lvBuf, k);
      recDataBytes += k;
      n -= k;
    }
    prerollDone = true;
  }
  size_t n;
  while ((n = tape::ringRead(lvBuf, sizeof lvBuf)) > 0) recWriteLevels(n);
}

static void finishRec(bool userStop) {
  tape::stop();
  tape::Stats st = tape::stats();
  if (!st.started) {
    curFile.close();
    SD.remove("/" + curName);
    state = State::Idle;
    wifiResume();
    lastMsg = userStop ? "Registrazione annullata (nessun segnale)"
                       : "Registrazione annullata: nessun segnale entro il tempo limite";
    uiSetNote("REC annullata");
    Serial.println(lastMsg);
    return;
  }
  recDrain();
  if (recDataBytes & 1) { uint8_t z = WAV_LEVEL_LOW; curFile.write(&z, 1); }
  uint8_t h[44];
  wavMakeHeader(h, REC_SAMPLE_RATE, recDataBytes);
  curFile.seek(0);
  curFile.write(h, sizeof h);
  curFile.close();
  state = State::Idle;
  selectedFile = curName;
  prefs.putString("sel", curName);
  wifiResume();
  char b[240];
  snprintf(b, sizeof b,
           "Registrato %s: %.1f s, %u fronti. Overrun: %u, jitter max: %u us, freq. reale: %.0f Hz",
           curName.c_str(), recDataBytes / (float)REC_SAMPLE_RATE, (unsigned)st.edges,
           (unsigned)st.overruns, (unsigned)st.maxJitterUs, st.effectiveRate);
  lastMsg = String(b) + ". " + gapReport(st);
  scanFiles();
  uiSetNote("Salvato");
  Serial.println(lastMsg);
}

static void serviceRec() {
  tape::Stats st = tape::stats();
  if (state == State::RecArmed) {
    if (st.started) {
      state = State::Recording;
      lastMsg = "Registrazione in corso: " + curName;
      Serial.println(lastMsg);
    } else if (millis() - opStartMs > (uint32_t)REC_ARM_TIMEOUT_S * 1000) {
      finishRec(false);
    }
    return;
  }
  recDrain();
  // Fine registrazione:
  //  - linea tornata al livello di riposo (quello prima del primo fronte) e ferma da
  //    REC_SILENCE_STOP_S secondi. Il TI-74 tiene la linea bassa per ~10 s prima e dopo
  //    i dati: finche' resta bassa non e' "a riposo" e la registrazione continua.
  //  - in ogni caso, linea ferma da REC_HOLD_STOP_S secondi (sicurezza).
  // Lo stop per silenzio vale solo dopo REC_MIN_EDGES fronti: il PC-E500, aprendo CAS:,
  // manda un impulso isolato (2 fronti) e i dati arrivano dopo una pausa di qualche secondo.
  uint32_t silent = st.samples - st.lastEdgeSample;
  bool atRest = tape::inputLevel() == st.preLevel;
  bool dataSeen = st.edges >= REC_MIN_EDGES;
  if ((dataSeen && atRest && silent > (uint32_t)REC_SAMPLE_RATE * REC_SILENCE_STOP_S) ||
      silent > (uint32_t)REC_SAMPLE_RATE * REC_HOLD_STOP_S) {
    finishRec(false);
  }
}

// ---------------------------------------------------------------------------
// Comandi (da web o pulsanti)
// ---------------------------------------------------------------------------
static void stopCurrent() {
  if (state == State::Playing) finishPlay(true);
  else if (state == State::RecArmed || state == State::Recording) finishRec(true);
}

static void runPendingCmd() {
  Cmd c = pendingCmd;
  pendingCmd = Cmd::None;
  switch (c) {
    case Cmd::Play:
      if (state == State::Idle && !startPlay(pendingFile)) uiSetNote("Errore PLAY");
      break;
    case Cmd::Rec:
      if (state == State::Idle && !startRec()) uiSetNote("Errore REC");
      break;
    case Cmd::Stop: stopCurrent(); break;
    default: break;
  }
}

struct Button {
  int pin;
  bool stable = true, lastRead = true;
  uint32_t changed = 0;
  explicit Button(int p) : pin(p) {}
  bool pressed() {  // true sul fronte di pressione
    if (pin < 0) return false;
    bool r = digitalRead(pin);
    if (r != lastRead) { lastRead = r; changed = millis(); }
    if (millis() - changed > 30 && r != stable) {
      stable = r;
      return !stable;
    }
    return false;
  }
};
static Button btnPlay(PIN_BTN_PLAY), btnRec(PIN_BTN_REC);
static Button btnUp(PIN_BTN_UP), btnDown(PIN_BTN_DOWN);

// ---------------------------------------------------------------------------
// Display: lista dei file e schermate di stato
// ---------------------------------------------------------------------------
static std::vector<String> fileList;   // file WAV sulla SD, in ordine alfabetico
static int selIdx = -1;                // file selezionato nella lista
static float selDur = -1;              // durata del file selezionato (s)
static bool uiDirty = true;
static String uiNote;                  // messaggio breve dopo un'operazione
static uint32_t uiNoteUntil = 0;

static void uiSetNote(const String& n) {
  uiNote = n;
  uiNoteUntil = millis() + 6000;
  uiDirty = true;
}

static void updateSelInfo() {
  selDur = -1;
  if (selIdx < 0 || selIdx >= (int)fileList.size() || state != State::Idle || !sdOk) return;
  File f = SD.open("/" + fileList[selIdx], FILE_READ);
  WavInfo w;
  if (f && wavParse(f, w)) selDur = w.dataSize / (float)(w.blockAlign * w.sampleRate);
  if (f) f.close();
}

static void selectIndex(int i) {
  if (fileList.empty()) { selIdx = -1; selDur = -1; return; }
  int n = (int)fileList.size();
  selIdx = ((i % n) + n) % n;
  selectedFile = fileList[selIdx];
  updateSelInfo();
  uiDirty = true;
}

// Rilegge l'elenco dei WAV dalla SD (dopo caricamenti, registrazioni, ecc.)
static void scanFiles() {
  fileList.clear();
  if (sdOk) {
    File root = SD.open("/");
    if (root) {
      for (File f = root.openNextFile(); f && fileList.size() < 300; f = root.openNextFile()) {
        String n = f.name();
        int p = n.lastIndexOf('/');
        if (p >= 0) n = n.substring(p + 1);
        if (!f.isDirectory() && isWavName(n) && n[0] != '.') fileList.push_back(n);
        f.close();
      }
      root.close();
    }
  }
  std::sort(fileList.begin(), fileList.end(), [](const String& a, const String& b) {
    String x = a, y = b;
    x.toLowerCase();
    y.toLowerCase();
    return x < y;
  });
  int found = -1;
  for (size_t i = 0; i < fileList.size(); i++) if (fileList[i] == selectedFile) found = (int)i;
  if (found >= 0) selectIndex(found);
  else if (!fileList.empty()) selectIndex(0);
  else { selIdx = -1; selDur = -1; }
  updateRecInfo();   // prossimo nome di registrazione e spazio libero
  uiDirty = true;
}

static String recNextName;    // prossimo file di registrazione (schermata REC)
static uint32_t sdFreeMB = 0;

static String nextRecName();
static void updateRecInfo() {
  if (!sdOk) { recNextName = ""; sdFreeMB = 0; return; }
  recNextName = nextRecName();
  uint64_t total = SD.totalBytes(), used = SD.usedBytes();
  sdFreeMB = total > used ? (uint32_t)((total - used) >> 20) : 0;
  uiDirty = true;
}

static void setPage(int p) {
  page = p;
  if (p == PAGE_REC || p == PAGE_HOME) updateRecInfo();
  if (p == PAGE_PLAY) updateSelInfo();
  uiDirty = true;
}

static String shortName(const String& n) {
  return isWavName(n) ? n.substring(0, n.length() - 4) : n;
}

static String fmtTime(float sec) {
  if (sec < 0) sec = 0;
  int s = (int)sec;
  char b[16];
  snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
  return String(b);
}

static String ipText() {
  if (wifiSuspended) return "Wi-Fi sospeso";
  if ((WiFi.getMode() & WIFI_MODE_STA) && WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString();
  // Access point di riserva: alterna la scritta all'indirizzo (che con l'indirizzo fisso e'
  // uguale a quello della rete di casa, ma non e' raggiungibile dalla rete di casa)
  if (WiFi.getMode() & WIFI_MODE_AP)
    return ((millis() / 2000) % 2) ? String("Access point") : WiFi.softAPIP().toString();
  return "Wi-Fi assente";
}

// Qualita' del segnale Wi-Fi per il display: 0..4 tacche, -1 access point, -2 Wi-Fi spento
static int8_t sigLevel = -2;
static int sigRssi = 0;
static void sigUpdate() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 2000) return;
  last = now;
  int8_t lv;
  if (wifiSuspended) lv = -2;
  else if ((WiFi.getMode() & WIFI_MODE_STA) && WiFi.status() == WL_CONNECTED) {
    sigRssi = WiFi.RSSI();
    lv = sigRssi >= -55 ? 4 : sigRssi >= -65 ? 3 : sigRssi >= -72 ? 2 : sigRssi >= -80 ? 1 : 0;
  } else if (WiFi.getMode() & WIFI_MODE_AP) lv = -1;
  else lv = -2;
  if (lv != sigLevel) { sigLevel = lv; uiDirty = true; }
}

// Tacche al centro della riga 5, tra "<REC" e "PLAY>" (pixel x 24..53, y 40..47)
static void drawSignal() {
  if (sigLevel == -1) { lcd::text(5, 5, "AP"); return; }
  if (sigLevel == -2) { lcd::text(5, 5, "--"); return; }
  static const uint8_t hgt[4] = {2, 3, 5, 7};
  for (int i = 0; i < 4; i++) {
    int x0 = 30 + i * 5;
    int h = (i < sigLevel) ? hgt[i] : 1;   // tacca vuota: solo la base
    for (int x = x0; x < x0 + 3; x++)
      for (int y = 47; y > 47 - h; y--) lcd::invertPixel(x, y);
  }
}

static void uiHeader(const String& t) {
  lcd::fillRow(0, true);
  lcd::textCenter(0, t.c_str(), true);
}

// Schermata immediata per le operazioni che bloccano il programma (es. copia su SD)
static void uiBusy(const char* line1, const String& line2) {
  if (!lcd::ok()) return;
  lcd::clear();
  uiHeader("* PocketTape *");
  lcd::textCenter(2, line1);
  lcd::textCenter(3, shortName(line2).c_str());
  lcd::textCenter(5, "attendere...");
  lcdFlush();
}

static void uiDraw() {
  if (!lcd::ok()) return;
  static uint32_t last = 0;
  static bool lastBeat = false;
  uint32_t now = millis();
  bool beat = (now % 2000) < 250;           // battito: 250 ms ogni 2 s
  if (beat != lastBeat) { lastBeat = beat; uiDirty = true; }
  if (!uiDirty && now - last < 250) return;
  last = now;
  uiDirty = false;

  lcd::clear();
  tape::Stats st = tape::stats();
  char b[32];
  if (dl.active) {
    // Schermata di download: nome, avanzamento e velocita'. Il joystick e' ignorato.
    uiHeader("DOWNLOAD");
    lcd::text(0, 2, shortName(dl.name).c_str());
    snprintf(b, sizeof b, "%lu/%luKB", (unsigned long)(dl.sent / 1024), (unsigned long)(dl.size / 1024));
    lcd::text(0, 3, b);
    lcd::bar(4, dl.size ? dl.sent / (float)dl.size : 0);
    uint32_t ms = now - dl.t0;
    snprintf(b, sizeof b, "%lu KB/s", ms ? (unsigned long)(dl.sent / ms) : 0UL);
    lcd::text(0, 5, b);
  } else switch (state) {
    case State::Idle:
      if (page == PAGE_HOME) {
        uiHeader("* PocketTape *");
        lcd::fillRow(1, true);            // riga dell'indirizzo IP in negativo
        lcd::textCenter(1, ipText().c_str(), true);
        snprintf(b, sizeof b, "File WAV: %d", (int)fileList.size());
        lcd::text(0, 2, sdOk ? b : "SD assente");
        if (sdOk) {
          snprintf(b, sizeof b, "Libero %luMB", (unsigned long)sdFreeMB);
          lcd::text(0, 3, b);
        }
        if (now < uiNoteUntil) lcd::text(0, 4, uiNote.c_str());
        lcd::hline(39);                   // separatore sopra i comandi (ottavo pixel della riga 4)
        lcd::text(0, 5, "<REC", true);    // indicazioni di navigazione in negativo
        lcd::text(9, 5, "PLAY>", true);
        drawSignal();                     // qualita' del segnale Wi-Fi tra i due comandi
      } else if (page == PAGE_PLAY) {
        uiHeader("< PLAY");
        if (!sdOk) {
          lcd::textCenter(2, "SD assente");
        } else if (fileList.empty()) {
          lcd::textCenter(2, "Nessun WAV");
        } else {
          int n = (int)fileList.size();
          int top = selIdx - 1;
          if (top > n - 3) top = n - 3;
          if (top < 0) top = 0;
          for (int r = 0; r < 3 && top + r < n; r++) {
            int i = top + r;
            bool sel = (i == selIdx);
            if (sel) lcd::fillRow(1 + r, true);
            lcd::text(0, 1 + r, shortName(fileList[i]).c_str(), sel);
          }
        }
        lcd::hline(31);                   // separatore sopra posizione e durata (ottavo pixel della riga 3)
        if (now < uiNoteUntil) {
          lcd::text(0, 4, uiNote.c_str());
        } else if (selIdx >= 0) {
          snprintf(b, sizeof b, "%d/%d", selIdx + 1, (int)fileList.size());
          lcd::text(0, 4, b);
          if (selDur >= 0) {
            String t = fmtTime(selDur);
            lcd::text(lcd::COLS - (int)t.length(), 4, t.c_str());
          }
        }
        lcd::text(0, 5, "OK = avvia");
      } else {  // PAGE_REC
        uiHeader("REC >");
        if (!sdOk) {
          lcd::textCenter(2, "SD assente");
        } else {
          lcd::text(0, 1, "Prossimo file:");
          lcd::text(0, 2, shortName(recNextName).c_str());
          snprintf(b, sizeof b, "Libero %luMB", (unsigned long)sdFreeMB);
          lcd::text(0, 3, b);
        }
        if (now < uiNoteUntil) lcd::text(0, 4, uiNote.c_str());
        lcd::hline(39);                   // separatore sopra il comando (ottavo pixel della riga 4)
        lcd::text(0, 5, "OK = registra");
      }
      break;
    case State::RecArmed:
      uiHeader("REC");
      lcd::textCenter(2, "Attendo il");
      lcd::textCenter(3, "segnale...");
      lcd::text(0, 5, "OK = annulla");
      break;
    case State::Recording:
      uiHeader("REC " + fmtTime(st.samples / (float)REC_SAMPLE_RATE));
      lcd::text(0, 2, shortName(curName).c_str());
      snprintf(b, sizeof b, "fronti %lu", (unsigned long)st.edges);
      lcd::text(0, 3, b);
      if (st.overruns) lcd::text(0, 4, "OVERRUN!");
      lcd::text(0, 5, "OK = stop");
      break;
    case State::Playing: {
      float pos = st.samples / (float)curWav.sampleRate;
      float total = curWav.dataSize / (float)(curWav.blockAlign * curWav.sampleRate);
      uiHeader("PLAY " + fmtTime(pos));
      lcd::text(0, 2, shortName(curName).c_str());
      String t = fmtTime(pos) + " / " + fmtTime(total);
      lcd::text(0, 3, t.c_str());
      lcd::bar(4, total > 0 ? pos / total : 0);
      lcd::text(0, 5, "OK = stop");
      break;
    }
  }
  // Battito: un quadratino 4x4 in alto a sinistra si inverte per 250 ms ogni 2 s
  if (beat)
    for (int y = 0; y < 4; y++)
      for (int x = 0; x < 4; x++) lcd::invertPixel(x, y);
  lcdFlush();
}

// ---------------------------------------------------------------------------
// Joystick: due assi analogici trasformati in "tasti", con isteresi e
// ripetizione automatica su SU/GIU' tenendo il joystick spostato.
// ---------------------------------------------------------------------------
#if JOY_ENABLED
static int joyCx = 2048, joyCy = 2048;
static int8_t joyX = 0, joyY = 0;                 // -1, 0, +1
static uint32_t joyLastSample = 0, joyHoldStart = 0, joyNextRepeat = 0;
static Button joySw(PIN_JOY_SW);

static int joyRead(int pin) {
  long sum = 0;
  for (int i = 0; i < 4; i++) sum += analogRead(pin);
  return (int)(sum / 4);
}

static void joyBegin() {
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  analogReadResolution(12);
  long sx = 0, sy = 0;
  for (int i = 0; i < 16; i++) {   // posizione di riposo: non toccare il joystick all'avvio
    sx += analogRead(PIN_JOY_X);
    sy += analogRead(PIN_JOY_Y);
    delay(2);
  }
  joyCx = (int)(sx / 16);
  joyCy = (int)(sy / 16);
  Serial.printf("Joystick: centro X=%d Y=%d (VRx GPIO%d, VRy GPIO%d, SW GPIO%d)\n", joyCx, joyCy,
                PIN_JOY_X, PIN_JOY_Y, PIN_JOY_SW);
}

// Stato di un asse con isteresi
static int8_t joyAxis(int v, int center, int8_t prev, bool invert) {
  int d = v - center;
  if (invert) d = -d;
  if (prev == 0) return d > JOY_THRESHOLD ? 1 : (d < -JOY_THRESHOLD ? -1 : 0);
  if (prev > 0) return d > JOY_RELEASE ? 1 : (d < -JOY_THRESHOLD ? -1 : 0);
  return d < -JOY_RELEASE ? -1 : (d > JOY_THRESHOLD ? 1 : 0);
}

static void joyService(bool& up, bool& down, bool& left, bool& right, bool& ok) {
  ok = joySw.pressed();
  uint32_t now = millis();
  // Durante REC e PLAY niente letture analogiche: ogni analogRead blocca gli interrupt per
  // decine di microsecondi e fa perdere campioni del nastro (misurato: 8 letture ogni 20 ms
  // = 400 gruppi di campioni persi al secondo). In quel momento serve solo la pressione (STOP).
  if (state != State::Idle) {
    joyX = joyY = 0;
    return;
  }
  if (now - joyLastSample < 20) return;
  joyLastSample = now;
  int rx = joyRead(PIN_JOY_X), ry = joyRead(PIN_JOY_Y);
  int8_t x = joyAxis(rx, joyCx, joyX, settings.joyInvX);
  int8_t y = joyAxis(ry, joyCy, joyY, settings.joyInvY);
  if (x != joyX) {
    joyX = x;
    if (x > 0) right = true;
    if (x < 0) left = true;
    Serial.printf("Joystick: %s (X=%d Y=%d)\n", x > 0 ? "DESTRA" : x < 0 ? "SINISTRA" : "X al centro", rx, ry);
  }
  if (y != joyY) {
    joyY = y;
    if (y < 0) up = true;
    if (y > 0) down = true;
    joyHoldStart = now;
    joyNextRepeat = now + 450;   // prima ripetizione dopo 0,45 s
    Serial.printf("Joystick: %s (X=%d Y=%d)\n", y < 0 ? "SU" : y > 0 ? "GIU'" : "Y al centro", rx, ry);
  } else if (y != 0 && (int32_t)(now - joyNextRepeat) >= 0) {
    if (y < 0) up = true;
    else down = true;
    joyNextRepeat = now + ((now - joyHoldStart) > 2000 ? 60 : 150);  // poi piu' veloce
  }
}
#endif

static void handleButtons() {
  bool evOk = btnPlay.pressed(), evRecBtn = btnRec.pressed();
  bool evUp = btnUp.pressed(), evDown = btnDown.pressed();
  bool evLeft = false, evRight = false;
#if JOY_ENABLED
  bool jUp = false, jDown = false, jLeft = false, jRight = false, jOk = false;
  joyService(jUp, jDown, jLeft, jRight, jOk);
  evOk |= jOk;
  evUp |= jUp;
  evDown |= jDown;
  evLeft = jLeft;
  evRight = jRight;
#endif
  if (dl.active) return;   // durante il download joystick e pulsanti non fanno nulla
  // Durante REC o PLAY: il pulsante ferma, destra/sinistra sono bloccati
  if (state != State::Idle) {
    if (evOk || evRecBtn) pendingCmd = Cmd::Stop;
    return;
  }
  if (evLeft && page > PAGE_REC) setPage(page - 1);
  if (evRight && page < PAGE_PLAY) setPage(page + 1);
  if (evRecBtn) {               // pulsante REC separato (se usato): registra subito
    setPage(PAGE_REC);
    pendingCmd = Cmd::Rec;
    return;
  }
  if (page == PAGE_PLAY) {
    if (selIdx >= 0) {
      if (evUp) selectIndex(selIdx - 1);
      if (evDown) selectIndex(selIdx + 1);
    }
    if (evOk) {
      pendingFile = selectedFile.length() ? selectedFile : firstWav();
      if (pendingFile.length()) pendingCmd = Cmd::Play;
      else uiSetNote("Nessun WAV");
    }
  } else if (page == PAGE_REC) {
    if (evOk) pendingCmd = Cmd::Rec;
  }
}

// ---------------------------------------------------------------------------
// Web
// ---------------------------------------------------------------------------
static const char* stateName() {
  switch (state) {
    case State::RecArmed:  return "armed";
    case State::Recording: return "rec";
    case State::Playing:   return "play";
    default:               return "idle";
  }
}

static void sendJson(const String& s, int code = 200) { server.send(code, "application/json", s); }

static void sendResult(bool ok, const String& msg) {
  sendJson(String("{\"ok\":") + (ok ? "true" : "false") + ",\"msg\":\"" + jsonEscape(msg) + "\"}",
           ok ? 200 : 400);
}

static void handleStatus() {
  tape::Stats st = tape::stats();
  String j = "{";
  j += "\"state\":\"" + String(stateName()) + "\"";
  j += ",\"msg\":\"" + jsonEscape(lastMsg) + "\"";
  j += ",\"file\":\"" + jsonEscape(state == State::Idle ? String() : curName) + "\"";
  j += ",\"sel\":\"" + jsonEscape(selectedFile) + "\"";
  j += ",\"sd\":" + String(sdOk ? "true" : "false");
  float pos = 0, total = 0;
  if (state == State::Playing) {
    pos = st.samples / (float)curWav.sampleRate;
    total = curWav.dataSize / (float)(curWav.blockAlign * curWav.sampleRate);
  } else if (state == State::Recording) {
    pos = st.samples / (float)REC_SAMPLE_RATE;
  }
  j += ",\"pos\":" + String(pos, 1) + ",\"total\":" + String(total, 1);
  j += ",\"edges\":" + String(st.edges);
  j += ",\"overruns\":" + String(st.overruns) + ",\"underruns\":" + String(st.underruns);
  j += ",\"jitter\":" + String(st.maxJitterUs);
  j += ",\"level\":" + String(tape::inputLevel());
  j += ",\"wifiOff\":" + String(settings.wifiOff ? "true" : "false");
  j += ",\"invIn\":" + String(settings.invIn ? "true" : "false");
  j += ",\"invOut\":" + String(settings.invOut ? "true" : "false");
  j += ",\"copying\":" + String(copyPending ? "true" : "false");
  j += ",\"lcd\":" + String(lcd::ok() ? "true" : "false");
  j += ",\"lcdC\":" + String(settings.lcdContrast);
  j += ",\"lcdRot\":" + String(lcd::rotate180() ? "true" : "false");
  j += ",\"joy\":" + String(JOY_ENABLED ? "true" : "false");
  j += ",\"joyInvX\":" + String(settings.joyInvX ? "true" : "false");
  j += ",\"joyInvY\":" + String(settings.joyInvY ? "true" : "false");
  j += ",\"upMax\":" + String(uploadMax() / 1024);
  j += "}";
  sendJson(j);
}

static void handleList() {
  if (!sdOk) { sendResult(false, "SD non disponibile"); return; }
  File root = SD.open("/");
  if (!root) { sendResult(false, "SD non leggibile"); return; }
  String j = "[";
  bool first = true;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String n = f.name();
    int p = n.lastIndexOf('/');
    if (p >= 0) n = n.substring(p + 1);
    if (!f.isDirectory() && isWavName(n) && n[0] != '.') {
      WavInfo w;
      float dur = -1;
      uint32_t rate = 0;
      if (state == State::Idle && wavParse(f, w)) {
        dur = w.dataSize / (float)(w.blockAlign * w.sampleRate);
        rate = w.sampleRate;
      }
      if (!first) j += ',';
      first = false;
      j += "{\"name\":\"" + jsonEscape(n) + "\",\"size\":" + String((uint32_t)f.size()) +
           ",\"dur\":" + String(dur, 1) + ",\"rate\":" + String(rate) + "}";
    }
    f.close();
  }
  j += "]";
  sendJson(j);
}

static void handlePlay() {
  String n = server.arg("f");
  if (state != State::Idle) { sendResult(false, "Occupato: premi prima STOP"); return; }
  if (!validExistingName(n) || !SD.exists("/" + n)) { sendResult(false, "File non trovato"); return; }
  pendingFile = n;
  pendingCmd = Cmd::Play;
  sendResult(true, "Avvio riproduzione di " + n);
}

static void handleRec() {
  if (state != State::Idle) { sendResult(false, "Occupato: premi prima STOP"); return; }
  pendingCmd = Cmd::Rec;
  sendResult(true, "Registrazione armata");
}

static void handleStop() {
  pendingCmd = Cmd::Stop;
  sendResult(true, "Stop");
}

static void handleSelect() {
  String n = server.arg("f");
  if (!validExistingName(n)) { sendResult(false, "Nome non valido"); return; }
  selectedFile = n;
  prefs.putString("sel", n);
  for (size_t i = 0; i < fileList.size(); i++) if (fileList[i] == n) selectIndex((int)i);
  sendResult(true, "Selezionato " + n + " (tasto PLAY)");
}

static void handleDelete() {
  String n = server.arg("f");
  if (state != State::Idle) { sendResult(false, "Occupato"); return; }
  if (!validExistingName(n)) { sendResult(false, "Nome non valido"); return; }
  if (dl.active && dl.name == n) { sendResult(false, "Download in corso"); return; }
  bool ok = SD.remove("/" + n);
  if (ok && selectedFile == n) { selectedFile = ""; prefs.putString("sel", ""); }
  if (ok) scanFiles();
  sendResult(ok, ok ? "Cancellato " + n : "Impossibile cancellare " + n);
}

static void handleRename() {
  String from = server.arg("f");
  String to = sanitizeName(server.arg("to"));
  if (state != State::Idle) { sendResult(false, "Occupato"); return; }
  if (!validExistingName(from) || to.length() == 0) { sendResult(false, "Nome non valido (serve .wav)"); return; }
  if (SD.exists("/" + to)) { sendResult(false, "Esiste gia' " + to); return; }
  if (dl.active && dl.name == from) { sendResult(false, "Download in corso"); return; }
  bool ok = SD.rename("/" + from, "/" + to);
  if (ok) {
    if (selectedFile == from) selectedFile = to;
    scanFiles();
  }
  sendResult(ok, ok ? "Rinominato in " + to : "Rinomina fallita");
}


static void dlFinish(const char* why) {
  uint32_t ms = millis() - dl.t0;
  Serial.printf("Download %s: %u di %u byte in %u ms (%u KB/s; lettura SD %u ms)%s%s, AP %s canale %d, "
                "segnale %d dBm, heap minimo %u\n",
                dl.name.c_str(), (unsigned)dl.sent, (unsigned)dl.size, (unsigned)ms,
                ms ? (unsigned)(dl.sent / ms) : 0, (unsigned)dl.tRead, why ? " INTERROTTO: " : "",
                why ? why : "", WiFi.BSSIDstr().c_str(), (int)WiFi.channel(), WiFi.RSSI(),
                (unsigned)ESP.getMinFreeHeap());
  Serial.printf("  pause oltre 300 ms: %u, in totale %u ms, la piu' lunga %u ms; pagina web: %u ms in "
                "totale, max %u ms per richiesta\n",
                (unsigned)dl.stalls, (unsigned)dl.stallMs, (unsigned)dl.maxStall, (unsigned)dl.webMs,
                (unsigned)dl.webMax);
  // lo stesso riepilogo anche nella pagina web, per chi non ha il monitor seriale
  char b[280];
  snprintf(b, sizeof b, "Download %s: %u KB in %.1f s (%u KB/s)%s%s. Pause oltre 300 ms: %u, totale %.1f s, "
           "la piu' lunga %.1f s; pagina web max %u ms; AP %s, segnale %d dBm",
           dl.name.c_str(), (unsigned)(dl.sent / 1024), ms / 1000.0f, ms ? (unsigned)(dl.sent / ms) : 0,
           why ? ", INTERROTTO: " : "", why ? why : "", (unsigned)dl.stalls, dl.stallMs / 1000.0f,
           dl.maxStall / 1000.0f, (unsigned)dl.webMax, WiFi.BSSIDstr().c_str(), WiFi.RSSI());
  lastMsg = b;
  dl.file.close();
  dl.client.stop();
  dl.active = false;
  setPage(PAGE_HOME);
  uiSetNote(why ? "DL interrotto" : "Download OK");
}

static void dlService() {
  if (!dl.active) return;
  if (!dl.client.connected()) { dlFinish("il browser ha chiuso"); return; }
  dl.calls++;
  // al massimo ~20 ms per giro del loop
  uint32_t start = millis();
  while (millis() - start < 20) {
    if (dl.bufOff >= dl.bufLen) {
      if (dl.sent >= dl.size) { dlFinish(nullptr); return; }
      uint32_t a = millis();
      int r = dl.file.read(dlBuf, sizeof dlBuf);
      dl.tRead += millis() - a;
      if (r <= 0) { dlFinish("errore di lettura SD"); return; }
      dl.bufLen = r;
      dl.bufOff = 0;
    }
    int w = ::send(dl.client.fd(), dlBuf + dl.bufOff, dl.bufLen - dl.bufOff, MSG_DONTWAIT);
    if (w > 0) {
      uint32_t now = millis(), gap = now - dl.lastProgress;
      if (gap > 300) {
        dl.stalls++;
        dl.stallMs += gap;
        if (gap > dl.maxStall) dl.maxStall = gap;
      }
      dl.calls = 0;
      dl.webInStall = 0;
      dl.bufOff += w;
      dl.sent += w;
      dl.lastProgress = now;
    } else if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
      dlFinish("errore di rete");
      return;
    } else {
      break;   // buffer di invio pieno: si riprova al prossimo giro
    }
  }
  if (millis() - dl.lastProgress > 30000) dlFinish("nessun progresso per 30 s");
}

static void dlAbort(const char* why) {
  if (dl.active) dlFinish(why);
}

static void handleDownload() {
  String n = server.arg("f");
  if (!validExistingName(n)) { server.send(400, "text/plain", "nome non valido"); return; }
  if (state != State::Idle) { server.send(409, "text/plain", "nastro in uso: riprova alla fine"); return; }
  if (dl.active) { server.send(503, "text/plain", "un altro download e' in corso"); return; }
  File f = SD.open("/" + n, FILE_READ);
  if (!f) { server.send(404, "text/plain", "non trovato"); return; }
  dl.size = f.size();
  server.setContentLength(dl.size);
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + n + "\"");
  server.send(200, "audio/wav", "");
  dl.client = server.client();   // copia: il collegamento resta aperto dopo il gestore
  dl.client.setNoDelay(false);   // Nagle attivo (pacchetti pieni): misurato piu' veloce senza
  dl.file = f;
  dl.name = n;
  dl.sent = dl.bufLen = dl.bufOff = 0;
  dl.t0 = dl.lastProgress = millis();
  dl.tRead = 0;
  dl.calls = dl.stalls = dl.stallMs = dl.maxStall = dl.webMs = dl.webMax = dl.webInStall = 0;
  dl.active = true;
}

// ---------------------------------------------------------------------------
// Caricamento via web: il file arriva nella flash interna (LittleFS) e viene
// copiato sulla SD a Wi-Fi spento, perche' con il Wi-Fi attivo la scrittura
// su SD non e' affidabile su questo hardware.
// ---------------------------------------------------------------------------

static File upFile;
static String upName, upErr;
static uint32_t upBytes = 0;

static uint32_t flashFree() {
  if (!flashOk) return 0;
  size_t total = LittleFS.totalBytes(), used = LittleFS.usedBytes();
  size_t margin = 16 * 1024;  // spazio di servizio del filesystem
  return (total > used + margin) ? (uint32_t)(total - used - margin) : 0;
}

// Spazio disponibile per un caricamento: SD (scrittura diretta) o memoria interna
static uint32_t uploadMax() {
#if UPLOAD_DIRECT
  if (!sdOk) return 0;
  uint64_t total = SD.totalBytes(), used = SD.usedBytes(), margin = 64 * 1024;
  uint64_t f = (total > used + margin) ? total - used - margin : 0;
  return f > 0xFFFFFFFFULL ? 0xFFFFFFFFUL : (uint32_t)f;
#else
  return flashFree();
#endif
}

static uint32_t upStartMs = 0;
static uint32_t upTotal = 0;      // dimensione prevista (Content-Length, circa)
static uint32_t upLastDraw = 0;

// Schermata durante il caricamento dal web (il loop e' fermo: si disegna da qui)
static void uiUpload(bool force) {
  if (!lcd::ok()) return;
  uint32_t now = millis();
  if (!force && now - upLastDraw < 300) return;
  upLastDraw = now;
  char b[32];
  lcd::clear();
  uiHeader("CARICAMENTO");
  lcd::text(0, 2, shortName(upName).c_str());
  if (upTotal > 0) snprintf(b, sizeof b, "%lu/%luKB", (unsigned long)(upBytes / 1024), (unsigned long)(upTotal / 1024));
  else snprintf(b, sizeof b, "%lu KB", (unsigned long)(upBytes / 1024));
  lcd::text(0, 3, b);
  lcd::bar(4, upTotal > 0 ? upBytes / (float)upTotal : 0);
  lcd::text(0, 5, "attendere...");
  lcdFlush();
}

// Fine caricamento (riuscito o no): torna alla schermata centrale
static void uiUploadEnd(const char* note) {
  setPage(PAGE_HOME);
  uiSetNote(note);
}

static void handleUploadData() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upErr = "";
    upBytes = 0;
    upStartMs = millis();
    upTotal = 0;
    upName = sanitizeName(up.filename);
    if (state != State::Idle || copyPending) upErr = "Occupato: riprova tra qualche secondo";
    else if (!sdOk) upErr = "SD non disponibile";
    else if (!UPLOAD_DIRECT && !flashOk) upErr = "Memoria interna non disponibile";
    else if (upName.length() == 0) upErr = "Sono accettati solo file .wav";
    else {
      int len = server.clientContentLength();
      upTotal = len > 0 ? (uint32_t)len : 0;
#if !UPLOAD_DIRECT
      LittleFS.remove(STAGE_PATH);
#endif
      uint32_t freeB = uploadMax();
      if (len > 0 && (uint32_t)len > freeB + 1024) {
        upErr = "File troppo grande: " + String(len / 1024) + " KB, massimo " + String(freeB / 1024) + " KB";
      } else {
#if UPLOAD_DIRECT
        errno = 0;
        upFile = sdOpenWrite("/" + upName);
        if (!upFile) upErr = "Impossibile creare il file su SD (errno " + String(errno) + ": " + strerror(errno) + ")";
#else
        upFile = LittleFS.open(STAGE_PATH, "w");
        if (!upFile) upErr = "Impossibile creare il file in memoria interna";
#endif
      }
    }
    Serial.printf("Upload: inizio \"%s\" -> \"%s\": %s\n", up.filename.c_str(), upName.c_str(),
                  upErr.length() ? upErr.c_str()
                                 : (UPLOAD_DIRECT ? "scrittura diretta su SD" : "ricezione in memoria interna"));
    if (upErr.length()) uiUploadEnd("Errore carica");
    else uiUpload(true);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upFile) {
#if UPLOAD_DIRECT
      errno = 0;
      size_t w = sdWrite(upFile, up.buf, up.currentSize);
#else
      size_t w = upFile.write(up.buf, up.currentSize);
#endif
      if (w != up.currentSize) {
#if UPLOAD_DIRECT
        int e = errno;
        upErr = "Scrittura su SD fallita dopo " + String(upBytes + w) + " byte (errno " + String(e) + ": " +
                strerror(e) + ")";
        upFile.close();
        SD.remove("/" + upName);
#else
        upErr = "Memoria interna piena dopo " + String(upBytes / 1024) + " KB";
        upFile.close();
        LittleFS.remove(STAGE_PATH);
#endif
        Serial.printf("Upload: %s\n", upErr.c_str());
        uiUploadEnd("Errore carica");
      } else {
        upBytes += w;
        uiUpload(false);
      }
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upFile) {
      upFile.close();
      if (upErr.length() == 0) {
#if UPLOAD_DIRECT
        File chk = SD.open("/" + upName, FILE_READ);
        uint32_t sz = chk ? (uint32_t)chk.size() : 0;
        if (chk) chk.close();
        float secs = (millis() - upStartMs) / 1000.0f;
        if (sz != upBytes) {
          upErr = "Dimensione errata su SD: attesi " + String(upBytes) + " byte, trovati " + String(sz);
          SD.remove("/" + upName);
          lastMsg = "Errore nel caricamento di " + upName + ": " + upErr;
          uiSetNote("Errore carica");
        } else {
          lastMsg = "Caricato " + upName + " (" + String(upBytes / 1024) + " KB in " + String(secs, 1) +
                    " s, scrittura diretta)";
          uiSetNote("Caricato");
        }
        scanFiles();
        Serial.println(upErr.length() ? lastMsg : "Upload: " + lastMsg);
        Serial.printf("Upload: AP %s canale %d, segnale %d dBm, heap minimo %u\n", WiFi.BSSIDstr().c_str(),
                      (int)WiFi.channel(), WiFi.RSSI(), (unsigned)ESP.getMinFreeHeap());
#else
        copyName = upName;
        copySize = upBytes;
        copyPending = true;
        Serial.printf("Upload: ricevuti %u byte di \"%s\", copia su SD in attesa\n", (unsigned)upBytes,
                      upName.c_str());
#endif
      }
      setPage(PAGE_HOME);   // la nota (Caricato / Errore) e' gia' impostata sopra
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
#if UPLOAD_DIRECT
    SD.remove("/" + upName);
#else
    LittleFS.remove(STAGE_PATH);
#endif
    upErr = "Caricamento interrotto";
    Serial.printf("Upload: interrotto dopo %u byte\n", (unsigned)upBytes);
    uiUploadEnd("Interrotto");
  }
}

static void handleUploadDone() {
  if (upErr.length()) { sendResult(false, upErr); return; }
  String msg = UPLOAD_DIRECT ? lastMsg
                             : "Ricevuto " + upName + ": copia su SD in corso, Wi-Fi sospeso per qualche secondo";
  // "staged": la pagina deve attendere la copia su SD (Wi-Fi sospeso)
  sendJson(String("{\"ok\":true,\"staged\":") + (UPLOAD_DIRECT ? "false" : "true") + ",\"msg\":\"" +
           jsonEscape(msg) + "\"}");
}

// Copia il file ricevuto dalla flash interna alla SD, a Wi-Fi spento.
static void copyStagedToSd() {
  copyPending = false;
  setLed(true);
  uiBusy("Copia su SD", copyName);
  wifiSuspend(true);
  uint32_t t0 = millis();
  bool ok = false;
  String err;
  for (int attempt = 1; attempt <= 3 && !ok; attempt++) {
    File src = LittleFS.open(STAGE_PATH, "r");
    if (!src) { err = "file temporaneo mancante"; break; }
    errno = 0;
    File dst = sdOpenWrite("/" + copyName);
    if (!dst) {
      err = "creazione su SD fallita (errno " + String(errno) + ": " + strerror(errno) + ")";
      src.close();
      Serial.printf("Copia: tentativo %d, %s\n", attempt, err.c_str());
      continue;
    }
    uint32_t done = 0;
    bool wok = true;
    while (true) {
      size_t r = src.read(ioBuf, sizeof ioBuf);
      if (r == 0) break;
      errno = 0;
      size_t w = sdWrite(dst, ioBuf, r);
      if (w != r) {
        err = "scrittura su SD fallita dopo " + String(done) + " byte (errno " + String(errno) + ": " +
              strerror(errno) + ")";
        wok = false;
        break;
      }
      done += r;
    }
    src.close();
    dst.close();
    if (wok) {
      File chk = SD.open("/" + copyName, FILE_READ);
      uint32_t sz = chk ? (uint32_t)chk.size() : 0;
      if (chk) chk.close();
      if (done == copySize && sz == copySize) ok = true;
      else err = "dimensione errata: attesi " + String(copySize) + " byte, su SD " + String(sz);
    }
    if (!ok) {
      SD.remove("/" + copyName);
      Serial.printf("Copia: tentativo %d fallito: %s\n", attempt, err.c_str());
    }
  }
  LittleFS.remove(STAGE_PATH);
  wifiResume();
  scanFiles();
  uiSetNote(ok ? "Caricato" : "Errore copia");
  if (ok) {
    lastMsg = "Caricato " + copyName + " (" + String(copySize / 1024) + " KB, copia in " +
              String((millis() - t0) / 1000.0f, 1) + " s)";
  } else {
    lastMsg = "Errore nella copia di " + copyName + " su SD: " + err;
  }
  Serial.println(lastMsg);
}

static void handleSettings() {
  if (server.hasArg("wifiOff")) settings.wifiOff = server.arg("wifiOff") == "1";
  if (server.hasArg("invIn")) settings.invIn = server.arg("invIn") == "1";
  if (server.hasArg("invOut")) settings.invOut = server.arg("invOut") == "1";
  prefs.putBool("wifiOff", settings.wifiOff);
  prefs.putBool("invIn", settings.invIn);
  prefs.putBool("invOut", settings.invOut);
  if (server.hasArg("joyInvX") || server.hasArg("joyInvY")) {   // salvati: restano dopo il riavvio
    if (server.hasArg("joyInvX")) settings.joyInvX = server.arg("joyInvX") == "1";
    if (server.hasArg("joyInvY")) settings.joyInvY = server.arg("joyInvY") == "1";
    prefs.putBool("jInvX", settings.joyInvX);
    prefs.putBool("jInvY", settings.joyInvY);
  }
  if (server.hasArg("lcdRot")) {   // solo fino al riavvio: il valore fisso e' LCD_ROTATE_180
    lcd::setRotate180(server.arg("lcdRot") == "1");
    uiDirty = true;
    Serial.printf("Display: rotazione 180 %s (dalla pagina web)\n", lcd::rotate180() ? "si" : "no");
  }
  if (server.hasArg("lcdC")) {
    int c = server.arg("lcdC").toInt();
    settings.lcdContrast = (uint8_t)constrain(c, 0, 127);
    prefs.putUChar("lcdC", settings.lcdContrast);
    lcd::reinit(settings.lcdContrast);
    uiDirty = true;
    Serial.printf("Display: contrasto %u (dalla pagina web)\n", (unsigned)settings.lcdContrast);
  }
  tape::setInvert(settings.invIn, settings.invOut);
  sendResult(true, "Impostazioni salvate");
}

// ---------------------------------------------------------------------------
// Prova del display (dalla pagina web): inversione, contrasto e bias
// ---------------------------------------------------------------------------
static bool lcdTestPending = false;

static void lcdTestScreen(const char* l1, const char* l2) {
  lcd::clear();
  uiHeader("TEST DISPLAY");
  lcd::textCenter(2, l1);
  lcd::textCenter(3, l2);
  lcdFlush();
}

static void lcdTest() {
  lcdTestPending = false;
  if (!lcd::ok()) return;
  char b[20];
  Serial.println("Display: prova 1 - inversione");
  lcdTestScreen("Inverso?", "");
  lcd::rawCommand(0x0D);   // video inverso
  delay(1500);
  lcd::rawCommand(0x0C);   // normale
  lcdTestScreen("Normale", "");
  delay(800);
  Serial.println("Display: prova 2 - contrasto con bias attuale");
  for (int v = 10; v <= 120; v += 10) {
    snprintf(b, sizeof b, "Contrasto %d", v);
    lcdTestScreen(b, "");
    lcd::setContrast((uint8_t)v);
    Serial.printf("Display: contrasto %d\n", v);
    delay(700);
  }
  Serial.println("Display: prova 3 - bias con contrasto attuale");
  for (int bias = 0; bias < 8; bias++) {
    snprintf(b, sizeof b, "Bias %d", bias);
    lcdTestScreen(b, "");
    lcd::setBias((uint8_t)bias);
    lcd::setContrast(settings.lcdContrast);
    Serial.printf("Display: bias %d (contrasto %u)\n", bias, (unsigned)settings.lcdContrast);
    delay(1000);
  }
  lcd::setBias(LCD_BIAS);
  lcd::reinit(settings.lcdContrast);
  Serial.println("Display: prova finita");
  uiDirty = true;
}

static void handleLcdTest() {
  if (!lcd::ok()) { sendResult(false, "Display non attivo"); return; }
  if (state != State::Idle) { sendResult(false, "Occupato"); return; }
  lcdTestPending = true;
  sendResult(true, "Prova del display avviata: guarda il display (circa 20 s)");
}

static void webSetup() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/list", HTTP_GET, handleList);
  server.on("/api/play", HTTP_POST, handlePlay);
  server.on("/api/rec", HTTP_POST, handleRec);
  server.on("/api/stop", HTTP_POST, handleStop);
  server.on("/api/select", HTTP_POST, handleSelect);
  server.on("/api/delete", HTTP_POST, handleDelete);
  server.on("/api/rename", HTTP_POST, handleRename);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/lcdtest", HTTP_POST, handleLcdTest);
  server.on("/api/download", HTTP_GET, handleDownload);
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
  server.onNotFound([] { server.send(404, "text/plain", "non trovato"); });
  server.begin();
}

// ---------------------------------------------------------------------------
void setup() {
#if ARDUINO_USB_CDC_ON_BOOT
  // Seriale USB del C3: se il cavo e' collegato a un PC ma nessun programma legge (monitor
  // chiuso), ogni scrittura aspetterebbe fino a 100 ms che il buffer si svuoti, rallentando
  // tutto il programma (joystick, display). Con timeout 0 i messaggi non letti si perdono
  // senza attese; il buffer piu' grande evita di perderli quando il monitor e' aperto.
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
#endif
  Serial.begin(115200);
  delay(200);
  Serial.println("\nPocketTape");
  {   // motivo dell'ultimo riavvio: distingue accensione, reset, crash e cali di alimentazione
    const char* r;
    switch (esp_reset_reason()) {
      case ESP_RST_POWERON:   r = "accensione"; break;
      case ESP_RST_EXT:       r = "pin di reset"; break;
      case ESP_RST_SW:        r = "riavvio software"; break;
      case ESP_RST_PANIC:     r = "crash (panic)"; break;
      case ESP_RST_INT_WDT:   r = "watchdog interrupt"; break;
      case ESP_RST_TASK_WDT:  r = "watchdog task"; break;
      case ESP_RST_WDT:       r = "watchdog"; break;
      case ESP_RST_DEEPSLEEP: r = "uscita da deep sleep"; break;
      case ESP_RST_BROWNOUT:  r = "calo di alimentazione (brownout)"; break;
      case ESP_RST_USB:       r = "reset dalla USB"; break;
      default:                r = "altro"; break;
    }
    Serial.printf("Avvio: motivo del riavvio %s (%d)\n", r, (int)esp_reset_reason());
  }
  lcd::preinit(PIN_LCD_SCE);  // display deselezionato prima di usare la SD sullo stesso bus

  if (PIN_LED >= 0) pinMode(PIN_LED, OUTPUT);
  setLed(false);
  if (PIN_BTN_PLAY >= 0) pinMode(PIN_BTN_PLAY, INPUT_PULLUP);
  if (PIN_BTN_REC >= 0) pinMode(PIN_BTN_REC, INPUT_PULLUP);
  if (PIN_BTN_UP >= 0) pinMode(PIN_BTN_UP, INPUT_PULLUP);
  if (PIN_BTN_DOWN >= 0) pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
#if JOY_ENABLED
  joyBegin();
#endif

  prefs.begin("sharptape", false);   // nome storico: cambiarlo azzererebbe le impostazioni salvate
  settings.wifiOff = prefs.getBool("wifiOff", DEFAULT_WIFI_OFF_DURING_TAPE);
  settings.invIn = prefs.getBool("invIn", DEFAULT_INVERT_IN);
  settings.invOut = prefs.getBool("invOut", DEFAULT_INVERT_OUT);
  settings.lcdContrast = prefs.getUChar("lcdC", DEFAULT_LCD_CONTRAST);
  settings.joyInvX = prefs.getBool("jInvX", JOY_INVERT_X);   // config.h vale finche' non si cambia dal web
  settings.joyInvY = prefs.getBool("jInvY", JOY_INVERT_Y);
  selectedFile = prefs.isKey("sel") ? prefs.getString("sel", "") : String();

  tape::setOutputInverted(TAPE_OUT_INVERTED);
  if (!tape::begin(PIN_TAPE_IN, PIN_TAPE_OUT)) Serial.println("Errore: timer non disponibile");
  tape::setInvert(settings.invIn, settings.invOut);

  sdSetup();
  if (!sdOk) lastMsg = "SD non trovata: controlla la scheda e i collegamenti";
  lcd::setRotate180(LCD_ROTATE_180);
  lcd::setBias(LCD_BIAS);
  if (lcd::begin(PIN_LCD_SCE, PIN_LCD_DC, PIN_LCD_RST, settings.lcdContrast, LCD_SPI_HZ)) {
    Serial.printf("Display: SCE GPIO%d, D/C GPIO%d, contrasto %u, rotazione 180: %s\n", PIN_LCD_SCE,
                  PIN_LCD_DC, (unsigned)settings.lcdContrast, lcd::rotate180() ? "si" : "no");
    uiBusy("Avvio", "");
  }
  scanFiles();
#if SD_BOOT_LONG_TEST
  if (sdOk) sdLongTest(1024 * 1024, "Wi-Fi spento");
#endif

  flashOk = LittleFS.begin(true);  // al primo avvio formatta la memoria interna
  if (flashOk) {
    LittleFS.remove(STAGE_PATH);   // avanzi di un caricamento interrotto
    Serial.printf("Memoria interna: %u KB, liberi per i caricamenti %u KB\n",
                  (unsigned)(LittleFS.totalBytes() / 1024), (unsigned)(flashFree() / 1024));
  } else {
    Serial.println("Memoria interna non disponibile: controlla che partitions.csv sia nella cartella dello sketch");
  }

  Serial.println(UPLOAD_DIRECT ? "Caricamento web: scrittura diretta su SD"
                              : "Caricamento web: tramite memoria interna");
  wifiSetup();
#if SD_BOOT_LONG_TEST
  if (sdOk) sdLongTest(1024 * 1024, "Wi-Fi acceso");
#endif
  webSetup();
}

void loop() {
  // Diagnosi: durata delle parti del loop; se un giro supera 100 ms lo scrive sul monitor
  uint32_t tL0 = millis();
  if (!wifiSuspended) {
    tape::setActivity(3);
    uint32_t w0 = millis();
    server.handleClient();
    if (dl.active) {   // diagnosi: tempo passato a servire la pagina web durante un download
      uint32_t d = millis() - w0;
      dl.webMs += d;
      dl.webInStall += d;
      if (d > dl.webMax) dl.webMax = d;
    }
    tape::setActivity(0);
  }
  dlService();
  uint32_t tL1 = millis();
  handleButtons();
  uint32_t tL2 = millis();
  if (pendingCmd != Cmd::None) runPendingCmd();
  if (copyPending && state == State::Idle) copyStagedToSd();
  if (lcdTestPending && state == State::Idle) lcdTest();
  wifiRetryService();

  switch (state) {
    case State::Playing:   servicePlay(); break;
    case State::RecArmed:
    case State::Recording: serviceRec(); break;
    case State::Idle: {
      static uint32_t lastSdTry = 0;
      if (!sdOk && millis() - lastSdTry > 5000) {
        lastSdTry = millis();
        if (sdSetup()) {
          lastMsg = "SD pronta";
          scanFiles();
        }
      }
      break;
    }
  }
  uint32_t tL3 = millis();
  sigUpdate();
  updateLed();
  uiDraw();
  uint32_t tL4 = millis();
  if (tL4 - tL0 > 100) {
    Serial.printf("Loop lento: %u ms (web %u, joystick %u, altro %u, display %u)\n",
                  (unsigned)(tL4 - tL0), (unsigned)(tL1 - tL0), (unsigned)(tL2 - tL1),
                  (unsigned)(tL3 - tL2), (unsigned)(tL4 - tL3));
  }
  if (state == State::Idle) delay(2);
}
