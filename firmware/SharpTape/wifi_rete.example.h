// ============================================================================
//  PocketTape - dati della rete Wi-Fi di casa
//  MODELLO: copialo come "wifi_rete.h" nella stessa cartella e inserisci i dati
//  della tua rete. wifi_rete.h non e' nel progetto: i nuovi zip non lo toccano.
// ============================================================================
#pragma once

// Rete di casa. Se WIFI_STA_SSID e' vuoto (o la connessione fallisce entro 15 s)
// l'ESP32 crea un proprio access point (vedi AP_SSID in config.h).
#define WIFI_STA_SSID   ""
#define WIFI_STA_PASS   ""

// Indirizzo fisso (facoltativo). Lascia "" per farlo assegnare dal router (DHCP):
// in quel caso l'indirizzo compare sul monitor seriale e sul display.
// Con l'indirizzo fisso anche l'access point di riserva usa lo stesso indirizzo.
#define WIFI_STATIC_IP  ""               // es. "192.168.2.50"
#define WIFI_GATEWAY    "192.168.2.1"    // indirizzo del router
#define WIFI_SUBNET     "255.255.255.0"
#define WIFI_DNS        "192.168.2.1"
