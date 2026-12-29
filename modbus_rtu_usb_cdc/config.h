// ===================================================================================
// Exempel på config.h för CH552 USB CDC Modbus RTU Server (wagiminator-ramverk)
// ===================================================================================

#pragma once

// Systemklocka: MÅSTE vara 24000000 (24 MHz) eller 16000000 (16 MHz) för stabil USB
#define F_CPU             24000000

// USB-beskrivningar (kan anpassas efter behov)
#define USB_VENDOR_ID     0x16C0    // VID
#define USB_PRODUCT_ID    0x27DD    // PID (CDC-ACM)
#define USB_DEVICE_VERSION 0x0100   // Version 1.0
#define USB_LANGUAGE      0x0409    // Engelska (US)
#define USB_MAX_POWER_MA  100       // Max strömförbrukning i mA

// USB-strängar
#define MANUF_STR         "CH552"
#define PROD_STR          "Modbus RTU Server"
#define SERIAL_STR        "MB0001"
