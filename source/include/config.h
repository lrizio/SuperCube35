// SuperSpot pin map and constants (see DESIGN.md section 2). SuperCube35: Waveshare ESP32-S3-Touch-LCD-3.5 (ESP32-S3R8, 320x480 ST7796 SPI TFT shown 480x320) + MMDVM hat.
#pragma once

#define FW_VERSION      "0.36.1"          // shown on screen; bump on every change

// Modem UART on the 2.54 mm header: GPIO44 = header pin 25 (RXD), GPIO43 = header pin 27 (TXD); console is native USB so UART0 is free.
// Kept as SuperCube40 (TX 44 / RX 43, verified there); swap if the modem does not answer. Simplex hat, powered from header 3V3 (pin 31) + GND (pin 29). 3.3 V logic.
#define PIN_MODEM_TX    44               // ESP32 TX  -> hat pin 8 (the hat's RX input)
#define PIN_MODEM_RX    43               // ESP32 RX  <- hat pin 10 (the hat's TX output)
#define PIN_MODEM_RST   -1               // not wired
#define MODEM_BAUD      115200
// Modem firmware update needs BOOT0 and reset wires, which are not fitted on this unit.
#define MODEM_BOOT_WIRES 0
#define PIN_MODEM_BOOT0 -1
#define PIN_MODEM_NRST  -1

// RF defaults (phase 1: receive + echo only). Copied from the existing WPSD hotspots' mmdvmhost configs: simplex, RX/TX level 50,
// TXInvert=1, TXDelay 100 ms. 434.800 MHz and module D chosen by the user (their other hotspots use other frequencies, all module D).
#define RF_RX_HZ        434900000UL
#define RF_TX_HZ        434900000UL
#define RF_POWER_PCT    50               // their hotspots use 100; kept lower for bench work
#define DSTAR_MODULE    'D'

// The user's own DMR identity (from their hotspots' mmdvmhost configs): shown as the callsign when this ID is heard.
#define DMR_OWN_ID      1234567UL        // <-- default DMR ID; set yours on the web page (System tab)
#define DMR_OWN_CALL    "N0CALL"         // <-- default callsign; set yours on the web page (System tab, "Your station")

// Station details sent to a DMR network in the login configuration (copied from the user's dmr-wpsd hotspot config).
#define DMR_LATITUDE    (0.0)            // <-- default position, decimal degrees, south and west negative (web page "Your station")
#define DMR_LONGITUDE   (0.0)
#define DMR_LOCATION    "Your town, grid"
#define DMR_DESCRIPTION "Your country"
#define DMR_URL         "https://www.qrz.com/db/N0CALL"
#define FCS_LOCATOR     "AA00AA"         // <-- default 6-character Maidenhead locator (web page "Your station")
