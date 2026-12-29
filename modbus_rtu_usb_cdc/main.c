// ===================================================================================
// Modbus RTU Server (Slave) över USB CDC för CH552 (wagiminator SDCC-ramverk)
// ===================================================================================

#include <stdint.h>
#include "src/system.h"                   // Systemklocka och grundfunktioner
#include "src/gpio.h"                     // GPIO-makron
#include "src/delay.h"                    // Fördröjningsfunktioner
#include "src/usb_cdc.h"                  // USB-CDC drivrutin

// Prototyp för USB-avbrott (krävs i main-filen för SDCC)
void USB_interrupt(void);
void USB_ISR(void) __interrupt(INT_NO_USB) {
  USB_interrupt();
}

// Modbus-konfiguration
#define SLAVE_ID      0x01
#define NUM_REGS      16

// Lägg buffertar och register i XRAM (1 KB tillgängligt på CH552)
__xdata uint16_t holding_regs[NUM_REGS];
__xdata uint8_t  rx_buf[64];
__xdata uint8_t  tx_buf[64];

// Beräkna Modbus CRC16
uint16_t modbus_crc16(__xdata uint8_t *buf, uint8_t len) {
  uint16_t crc = 0xFFFF;
  for (uint8_t pos = 0; pos < len; pos++) {
    crc ^= (uint16_t)buf[pos];
    for (uint8_t i = 8; i != 0; i--) {
      if ((crc & 0x0001) != 0) {
        crc >>= 1;
        crc ^= 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

// Hjälpfunktion för att skicka hela svarsbufferten via wagiminators CDC
void cdc_send_frame(__xdata uint8_t *buf, uint8_t len) {
  for (uint8_t i = 0; i < len; i++) {
    CDC_write(buf[i]);
  }
  CDC_flush();                            // Tvinga fram USB-sändning direkt
}

// Skicka Modbus-felkod (Exception)
void send_exception(uint8_t func_code, uint8_t ex_code) {
  tx_buf[0] = SLAVE_ID;
  tx_buf[1] = func_code | 0x80;
  tx_buf[2] = ex_code;
  uint16_t crc = modbus_crc16(tx_buf, 3);
  tx_buf[3] = crc & 0xFF;                 // CRC Low
  tx_buf[4] = (crc >> 8) & 0xFF;          // CRC High
  cdc_send_frame(tx_buf, 5);
}

// Tolka och svara på inkommande Modbus-paket
void process_modbus_frame(uint8_t len) {
  if (len < 4) return;                    // Ogiltig längd
  if (rx_buf[0] != SLAVE_ID) return;      // Inte adresserat till oss

  // Kontrollera CRC16
  uint16_t rx_crc = (uint16_t)rx_buf[len - 2] | ((uint16_t)rx_buf[len - 1] << 8);
  if (modbus_crc16(rx_buf, len - 2) != rx_crc) return;

  uint8_t  func       = rx_buf[1];
  uint16_t start_addr = ((uint16_t)rx_buf[2] << 8) | rx_buf[3];

  // --- 0x03: Read Holding Registers ---
  if (func == 0x03) {
    if (len < 8) return;
    uint16_t reg_count = ((uint16_t)rx_buf[4] << 8) | rx_buf[5];
    
    // Max 28 register åt gången för att hålla svaret under 64 byte (1 USB-paket)
    if ((start_addr + reg_count) > NUM_REGS || reg_count == 0 || reg_count > 28) {
      send_exception(func, 0x02);         // Illegal Data Address
      return;
    }

    tx_buf[0] = SLAVE_ID;
    tx_buf[1] = 0x03;
    tx_buf[2] = (uint8_t)(reg_count * 2);

    uint8_t idx = 3;
    for (uint16_t i = 0; i < reg_count; i++) {
      uint16_t val = holding_regs[start_addr + i];
      tx_buf[idx++] = (val >> 8) & 0xFF;  // High byte
      tx_buf[idx++] = val & 0xFF;         // Low byte
    }

    uint16_t crc = modbus_crc16(tx_buf, idx);
    tx_buf[idx++] = crc & 0xFF;
    tx_buf[idx++] = (crc >> 8) & 0xFF;
    cdc_send_frame(tx_buf, idx);
  }

  // --- 0x06: Write Single Register ---
  else if (func == 0x06) {
    if (len < 8) return;
    if (start_addr >= NUM_REGS) {
      send_exception(func, 0x02);         // Illegal Data Address
      return;
    }

    holding_regs[start_addr] = ((uint16_t)rx_buf[4] << 8) | rx_buf[5];

    // Svaret på 0x06 är ett eko av hela förfrågan (8 byte)
    for (uint8_t i = 0; i < 8; i++) tx_buf[i] = rx_buf[i];
    cdc_send_frame(tx_buf, 8);
  }

  // --- 0x10: Write Multiple Registers ---
  else if (func == 0x10) {
    if (len < 9) return;
    uint16_t reg_count  = ((uint16_t)rx_buf[4] << 8) | rx_buf[5];
    uint8_t  byte_count = rx_buf[6];

    if ((start_addr + reg_count) > NUM_REGS || reg_count == 0 || byte_count != (reg_count * 2)) {
      send_exception(func, 0x02);         // Illegal Data Address
      return;
    }

    for (uint16_t i = 0; i < reg_count; i++) {
      uint8_t offset = 7 + (i * 2);
      holding_regs[start_addr + i] = ((uint16_t)rx_buf[offset] << 8) | rx_buf[offset + 1];
    }

    // Svar på 0x10: Slave ID, Func, Start Addr (2B), Reg Count (2B), CRC (2B)
    for (uint8_t i = 0; i < 6; i++) tx_buf[i] = rx_buf[i];
    uint16_t crc = modbus_crc16(tx_buf, 6);
    tx_buf[6] = crc & 0xFF;
    tx_buf[7] = (crc >> 8) & 0xFF;
    cdc_send_frame(tx_buf, 8);
  }

  // --- Okänd funktionskod ---
  else {
    send_exception(func, 0x01);           // Illegal Function
  }
}

// ===================================================================================
// Huvudprogram
// ===================================================================================
void main(void) {
  CLK_config();                           // Konfigurera klocka (ställ in 24 MHz i config.h)
  DLY_ms(10);                             // Vänta på stabil klocka
  CDC_init();                             // Initiera USB CDC

  // Lägg in testvärden i registren
  holding_regs[0] = 0x1234;
  holding_regs[1] = 42;

  while (1) {
    // Vänta tills data finns i USB-mottagningsbufferten
    if (CDC_available()) {
      DLY_ms(2);                          // Kort paus så hela USB-paketet hinner buffras
      uint8_t rx_idx = 0;
      
      while (CDC_available() && rx_idx < sizeof(rx_buf)) {
        rx_buf[rx_idx++] = CDC_read();
      }
      
      process_modbus_frame(rx_idx);
    }
  }
}
