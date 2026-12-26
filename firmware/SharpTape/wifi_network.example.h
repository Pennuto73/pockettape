// ============================================================================
//  PocketTape - home Wi-Fi network settings
//  TEMPLATE: copy it as "wifi_network.h" in the same folder and enter your network
//  details. wifi_network.h is not part of the project (.gitignore): updates never touch it.
//  (An older file named wifi_rete.h, with the same content, is also accepted.)
// ============================================================================
#pragma once

// Home network. If WIFI_STA_SSID is empty (or the connection fails within 30 s)
// the ESP32 creates its own access point (see AP_SSID in config.h).
#define WIFI_STA_SSID   ""
#define WIFI_STA_PASS   ""

// Static address (optional). Leave "" to get it from the router (DHCP):
// in that case the address appears on the serial monitor and on the display.
// With a static address the fallback access point uses the same address too.
#define WIFI_STATIC_IP  ""               // e.g. "192.168.2.50"
#define WIFI_GATEWAY    "192.168.2.1"    // router address
#define WIFI_SUBNET     "255.255.255.0"
#define WIFI_DNS        "192.168.2.1"
