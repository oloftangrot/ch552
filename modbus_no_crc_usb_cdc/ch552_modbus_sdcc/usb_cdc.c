#include <stdint.h>
#include <string.h>
#include "include/ch554.h"
#include "include/ch554_usb.h"
#include "usb_cdc.h"

__xdata __at (0x0000) uint8_t Ep0Buffer[DEFAULT_ENDP0_SIZE];
__xdata __at (0x0040) uint8_t Ep1Buffer[DEFAULT_ENDP1_SIZE];
__xdata __at (0x0080) uint8_t Ep2Buffer[2 * MAX_PACKET_SIZE]; // 0..63 RX, 64..127 TX

uint16_t SetupLen;
uint8_t SetupReq, UsbConfig;
const uint8_t *pDescr;

volatile __xdata uint8_t usb_rx_len = 0;
volatile __bit usb_tx_busy = 0;

__code uint8_t DevDesc[] = {
    0x12, 0x01, 0x10, 0x01, 0x02, 0x00, 0x00, DEFAULT_ENDP0_SIZE,
    0x86, 0x1A, 0x22, 0x57, 0x00, 0x01, 0x01, 0x02, 0x03, 0x01
};

__code uint8_t CfgDesc[] = {
    0x09, 0x02, 0x43, 0x00, 0x02, 0x01, 0x00, 0x80, 0x32,
    // Interface 0 (CDC Control)
    0x09, 0x04, 0x00, 0x00, 0x01, 0x02, 0x02, 0x01, 0x00,
    0x05, 0x24, 0x00, 0x10, 0x01,
    0x05, 0x24, 0x01, 0x00, 0x01,
    0x04, 0x24, 0x02, 0x02,
    0x05, 0x24, 0x06, 0x00, 0x01,
    0x07, 0x05, 0x81, 0x03, 0x08, 0x00, 0xFF,
    // Interface 1 (CDC Data)
    0x09, 0x04, 0x01, 0x00, 0x02, 0x0A, 0x00, 0x00, 0x00,
    0x07, 0x05, 0x02, 0x02, MAX_PACKET_SIZE, 0x00, 0x00, // EP2 OUT
    0x07, 0x05, 0x82, 0x02, MAX_PACKET_SIZE, 0x00, 0x00  // EP2 IN
};

__code uint8_t LangDesc[] = { 0x04, 0x03, 0x09, 0x04 };
__code uint8_t ManufDesc[] = { 0x0C, 0x03, 'C',0,'H',0,'5',0,'5',0,'2',0 };
__code uint8_t ProdDesc[]  = { 0x1A, 0x03, 'M',0,'o',0,'d',0,'b',0,'u',0,'s',0,' ',0,'N',0,'o',0,'C',0,'R',0,'C',0 };
__code uint8_t SerDesc[]   = { 0x0A, 0x03, '0',0,'0',0,'0',0,'1',0 };

__xdata uint8_t LineCoding[7] = { 0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08 }; // 115200 8N1

#define UsbSetupBuf ((PUSB_SETUP_REQ)Ep0Buffer)

void USBDeviceCfg(void) {
    USB_CTRL = 0x00;
    USB_CTRL &= ~bUC_HOST_MODE;
    USB_CTRL |= bUC_DEV_PU_EN | bUC_INT_BUSY | bUC_DMA_EN;
    USB_DEV_AD = 0x00;
    USB_CTRL &= ~bUC_LOW_SPEED;
    UDEV_CTRL &= ~bUD_LOW_SPEED;
    UDEV_CTRL = bUD_PD_DIS | bUD_PORT_EN;
}

void USBDeviceIntCfg(void) {
    USB_INT_EN |= bUIE_SUSPEND | bUIE_TRANSFER | bUIE_BUS_RST;
    USB_INT_FG |= 0x1F;
    IE_USB = 1;
    EA = 1;
}

void USBDeviceEndPointCfg(void) {
    UEP1_DMA = (uint16_t)Ep1Buffer;
    UEP2_DMA = (uint16_t)Ep2Buffer;
    UEP2_3_MOD = 0x0C; // EP2 TX & RX enable
    UEP1_CTRL = bUEP_AUTO_TOG | UEP_T_RES_NAK;
    UEP2_CTRL = bUEP_AUTO_TOG | UEP_T_RES_NAK | UEP_R_RES_ACK;
    UEP0_DMA = (uint16_t)Ep0Buffer;
    UEP4_1_MOD = 0x40;
    UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
}

void USB_CDC_Send(uint8_t *buf, uint8_t len) {
    if (len == 0 || len > MAX_PACKET_SIZE) return;
    while (usb_tx_busy); // Vänta om föregående paket fortfarande skickas
    usb_tx_busy = 1;
    memcpy(&Ep2Buffer[MAX_PACKET_SIZE], buf, len);
    UEP2_T_LEN = len;
    UEP2_CTRL = (UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_ACK;
}

void DeviceInterrupt(void) __interrupt (INT_NO_USB) {
    uint16_t len;
    if (UIF_TRANSFER) {
        switch (USB_INT_ST & (MASK_UIS_TOKEN | MASK_UIS_ENDP)) {
            case UIS_TOKEN_IN | 2:
                UEP2_T_LEN = 0;
                UEP2_CTRL = (UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                usb_tx_busy = 0;
                break;

            case UIS_TOKEN_OUT | 2:
                if (U_TOG_OK) {
                    usb_rx_len = USB_RX_LEN;
                    // Pausa vidare mottagning tills main() bearbetat paketet
                    UEP2_CTRL = (UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_NAK;
                }
                break;

            case UIS_TOKEN_SETUP | 0:
                len = USB_RX_LEN;
                if (len == sizeof(USB_SETUP_REQ)) {
                    SetupLen = ((uint16_t)UsbSetupBuf->wLengthH << 8) | UsbSetupBuf->wLengthL;
                    len = 0;
                    SetupReq = UsbSetupBuf->bRequest;
                    if ((UsbSetupBuf->bRequestType & USB_REQ_TYP_MASK) != USB_REQ_TYP_STANDARD) {
                        switch (SetupReq) {
                            case 0x20: // GET_LINE_CODING
                                pDescr = LineCoding;
                                len = sizeof(LineCoding);
                                break;
                            case 0x21: // SET_LINE_CODING
                            case 0x22: // SET_CONTROL_LINE_STATE
                                break;
                            default:
                                len = 0xFF;
                                break;
                        }
                    } else {
                        switch (SetupReq) {
                            case USB_GET_DESCRIPTOR:
                                switch (UsbSetupBuf->wValueH) {
                                    case 1: pDescr = DevDesc; len = sizeof(DevDesc); break;
                                    case 2: pDescr = CfgDesc; len = sizeof(CfgDesc); break;
                                    case 3:
                                        if (UsbSetupBuf->wValueL == 0) { pDescr = LangDesc; len = sizeof(LangDesc); }
                                        else if (UsbSetupBuf->wValueL == 1) { pDescr = ManufDesc; len = sizeof(ManufDesc); }
                                        else if (UsbSetupBuf->wValueL == 2) { pDescr = ProdDesc; len = sizeof(ProdDesc); }
                                        else { pDescr = SerDesc; len = sizeof(SerDesc); }
                                        break;
                                    default: len = 0xFF; break;
                                }
                                break;
                            case USB_SET_ADDRESS:
                                SetupLen = UsbSetupBuf->wValueL;
                                break;
                            case USB_GET_CONFIGURATION:
                                Ep0Buffer[0] = UsbConfig;
                                len = 1;
                                break;
                            case USB_SET_CONFIGURATION:
                                UsbConfig = UsbSetupBuf->wValueL;
                                break;
                            default:
                                len = 0xFF;
                                break;
                        }
                    }
                    if (len != 0xFF && len > 0 && SetupReq != USB_SET_ADDRESS) {
                        if (SetupLen > len) SetupLen = len;
                        len = SetupLen >= DEFAULT_ENDP0_SIZE ? DEFAULT_ENDP0_SIZE : SetupLen;
                        memcpy(Ep0Buffer, pDescr, len);
                        SetupLen -= len;
                        pDescr += len;
                    }
                } else {
                    len = 0xFF;
                }
                if (len == 0xFF) {
                    UEP0_CTRL = bUEP_R_TOG | bUEP_T_TOG | UEP_R_RES_STALL | UEP_T_RES_STALL;
                } else {
                    UEP0_T_LEN = len;
                    UEP0_CTRL = bUEP_R_TOG | bUEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
                }
                break;

            case UIS_TOKEN_IN | 0:
                switch (SetupReq) {
                    case USB_GET_DESCRIPTOR:
                        len = SetupLen >= DEFAULT_ENDP0_SIZE ? DEFAULT_ENDP0_SIZE : SetupLen;
                        memcpy(Ep0Buffer, pDescr, len);
                        SetupLen -= len;
                        pDescr += len;
                        UEP0_T_LEN = len;
                        UEP0_CTRL ^= bUEP_T_TOG;
                        break;
                    case USB_SET_ADDRESS:
                        USB_DEV_AD = (USB_DEV_AD & bUDA_GP_BIT) | SetupLen;
                        UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                        break;
                    default:
                        UEP0_T_LEN = 0;
                        UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
                        break;
                }
                break;

            case UIS_TOKEN_OUT | 0:
                UEP0_T_LEN = 0;
                UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_ACK;
                break;
        }
        UIF_TRANSFER = 0;
    }
    if (UIF_BUS_RST) {
        UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
        UEP1_CTRL = bUEP_AUTO_TOG | UEP_T_RES_NAK;
        UEP2_CTRL = bUEP_AUTO_TOG | UEP_T_RES_NAK | UEP_R_RES_ACK;
        USB_DEV_AD = 0x00;
        UIF_BUS_RST = 0;
    }
    if (UIF_SUSPEND) {
        UIF_SUSPEND = 0;
    }
}
