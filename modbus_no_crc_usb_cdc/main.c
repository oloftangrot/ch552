#include <stdint.h>
#include "include/ch554.h"
#include "include/ch554_usb.h"
#include "usb_cdc.h"

#define SLAVE_ID 1
#define NUM_REGS 10

__xdata uint16_t holding_regs[NUM_REGS] = {100, 200, 300, 400, 500, 0, 0, 0, 0, 0};
__xdata uint8_t tx_buf[64];

void CfgFsys(void) {
    SAFE_MOD = 0x55;
    SAFE_MOD = 0xAA;
    CLOCK_CFG = CLOCK_CFG & ~MASK_SYS_CK_SEL | 0x06; // 24 MHz intern oscillator
    SAFE_MOD = 0x00;
}

void send_exception(uint8_t *req, uint8_t code) {
    tx_buf[0] = req[0];
    tx_buf[1] = req[1];
    tx_buf[2] = 0x00;
    tx_buf[3] = 0x00;
    tx_buf[4] = 0x00;
    tx_buf[5] = 0x03;
    tx_buf[6] = req[6];
    tx_buf[7] = req[7] | 0x80;
    tx_buf[8] = code;
    USB_CDC_Send(tx_buf, 9);
}

void process_modbus(uint8_t *req, uint8_t len) {
    if (len < 8) return;
    if (req[6] != SLAVE_ID) return;

    uint8_t func = req[7];
    tx_buf[0] = req[0];
    tx_buf[1] = req[1];
    tx_buf[2] = 0x00;
    tx_buf[3] = 0x00;
    tx_buf[6] = SLAVE_ID;

    // 0x03: Read Holding Registers
    if (func == 0x03 && len >= 12) {
        uint16_t start = ((uint16_t)req[8] << 8) | req[9];
        uint16_t count = ((uint16_t)req[10] << 8) | req[11];

        if (count == 0 || count > 25 || (start + count) > NUM_REGS) {
            send_exception(req, 0x02);
            return;
        }

        uint8_t byte_count = count * 2;
        uint16_t mbap_len  = 3 + byte_count;

        tx_buf[4] = (mbap_len >> 8) & 0xFF;
        tx_buf[5] = mbap_len & 0xFF;
        tx_buf[7] = 0x03;
        tx_buf[8] = byte_count;

        for (uint8_t i = 0; i < count; i++) {
            uint16_t val = holding_regs[start + i];
            tx_buf[9 + (i * 2)]  = (val >> 8) & 0xFF;
            tx_buf[10 + (i * 2)] = val & 0xFF;
        }
        USB_CDC_Send(tx_buf, 6 + mbap_len);
    }
    // 0x06: Write Single Register
    else if (func == 0x06 && len >= 12) {
        uint16_t addr = ((uint16_t)req[8] << 8) | req[9];
        uint16_t val  = ((uint16_t)req[10] << 8) | req[11];

        if (addr >= NUM_REGS) {
            send_exception(req, 0x02);
            return;
        }

        holding_regs[addr] = val;
        for (uint8_t i = 0; i < 12; i++) {
            tx_buf[i] = req[i];
        }
        USB_CDC_Send(tx_buf, 12);
    }
    else {
        send_exception(req, 0x01);
    }
}

void main(void) {
    CfgFsys();
    USBDeviceCfg();
    USBDeviceEndPointCfg();
    USBDeviceIntCfg();

    uint16_t counter = 0;

    while (1) {
        // Exempeldata i register 5
        holding_regs[5] = counter++;

        if (usb_rx_len > 0) {
            process_modbus(Ep2Buffer, usb_rx_len);
            usb_rx_len = 0;
            // Återaktivera USB RX för nästa paket
            UEP2_CTRL = (UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_ACK;
        }
    }
}
