// ============================================================================
//  PocketTape - registratore a cassette digitale per pocket computer (Sharp, TI-74)
//  (PC-1261, PC-E500 e altri modelli con connettore a 11 pin)
//
//  Scheda:  ESP32-C3 (Super Mini / C3 Mini)
//  Core:    Arduino-ESP32 2.0.x o 3.x
//
//  - REC:  campiona il segnale MT OUT del pocket e lo salva come WAV su SD
//  - PLAY: riproduce un WAV della SD sul pin XIN del pocket
//  - pagina web per caricare/scaricare/cancellare i file e comandare il nastro
// ============================================================================
// Tutto il codice e' in app.cpp (setup/loop), tape.cpp, wav.h, webpage.h.
// Configurazione dei pin e del Wi-Fi: config.h
