#ifndef __USB_CDC_H__
#define __USB_CDC_H__

#include <stdint.h>

extern volatile __xdata uint8_t usb_rx_len;
extern __xdata uint8_t Ep2Buffer[]; // 64B OUT (RX) + 64B IN (TX)

void USBDeviceCfg(void);
void USBDeviceIntCfg(void);
void USBDeviceEndPointCfg(void);
void USB_CDC_Send(uint8_t *buf, uint8_t len);

#endif
