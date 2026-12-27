// ============================================================================
//  PocketTape - digital cassette recorder for pocket computers (Sharp, TI-74)
//  (PC-1261, PC-E500 and other models with the 11-pin connector; TI-74 DOCK-BUS)
//
//  Board:  ESP32-C3 (Super Mini / C3 Mini)
//  Core:   Arduino-ESP32 3.x; library: SdFat (Bill Greiman)
//
//  - REC:  samples the pocket's tape output and saves it as a WAV on the SD card
//  - PLAY: plays a WAV from the SD card into the pocket's tape input
//  - web page to upload/download/delete files and control the tape
// ============================================================================
// All the code is in app.cpp (setup/loop), tape.cpp, wav.h, webpage.h, lcd.cpp.
// Pin and Wi-Fi configuration: config.h
