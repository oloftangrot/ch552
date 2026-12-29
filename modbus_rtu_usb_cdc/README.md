# CH552 Modbus RTU Server (USB CDC) för SDCC

Detta projekt innehåller en komplett implementation av en **Modbus RTU-server (slav)** över **USB CDC** för mikrokontrollern **WCH CH552**, anpassad för kompilatorn **SDCC** och Stefan Wagners (**wagiminator**) CH552-bibliotek.

---

## Innehåll i paketet
* `main.c` – Huvudprogrammet med Modbus RTU-protokollstack och CRC16-beräkning.
* `config.h` – Exempelkonfiguration för systemklocka (24 MHz) och USB-deskriptorer.
* `README.md` – Denna dokumentation och installationsguide.

---

## Stödda Modbus-funktioner
* **Slave ID:** `0x01` (kan ändras via `#define SLAVE_ID` i `main.c`)
* **Antal register:** 16 st 16-bitars Holding Registers (`holding_regs[0..15]`)
* **Funktionskoder:**
  * `0x03` – Read Holding Registers (läs upp till 28 register åt gången i ett USB-paket)
  * `0x06` – Write Single Register (skriv till ett enskilt register)
  * `0x10` – Write Multiple Registers (skriv till flera register samtidigt)
* **Felhantering:** Returnerar standard Modbus Exception-koder (`0x01` Illegal Function, `0x02` Illegal Data Address).

---

## Installation & Kompilering (wagiminator-mallen)

1. **Hämta grundmallen:**
   Klona eller ladda ner ett USB CDC-exempel från wagiminators GitHub (t.ex. `CH552-USB-CDC` eller `CH552-USB-OLED`), vilket innehåller mappen `src/` med:
   * `system.h` / `system.c`
   * `gpio.h`
   * `delay.h` / `delay.c`
   * `usb_cdc.h` / `usb_cdc.c`
   * `usb_descr.h` / `usb_descr.c`
   * `usb_handler.h` / `usb_handler.c`
   * `Makefile`

2. **Ersätt filer:**
   * Kopiera `main.c` från detta arkiv och ersätt projektets befintliga `main.c`.
   * Kontrollera att `F_CPU` i din `config.h` är satt till `24000000` (se medföljande `config.h`).

3. **Kompilera med SDCC:**
   Kör följande kommando i projektets rotmapp:
   ```bash
   make bin
   ```

4. **Flasha till CH552:**
   Sätt CH552 i bootloader-läge (håll nere BOOT-knappen/koppla D+ till 3.3V vid anslutning till USB) och kör:
   ```bash
   make flash
   ```
   *(Kräver `chprog` eller `wchisp` installerat på datorn).*

---

## Viktigt att tänka på
* **Baudrate (115200):** Eftersom kommunikationen sker över hårdvaru-USB (Full Speed 12 Mbps) styr inte baudraten den fysiska överföringshastigheten, men din Modbus-klient (t.ex. Modbus Poll, QModMaster eller Python `pymodbus`) kommer att skicka en `SET_LINE_CODING`-begäran för **115200 baud, 8N1**. Wagiminators CDC-drivrutin hanterar detta automatiskt.
* **Minneshantering (`__xdata`):** CH552 har endast 256 byte intern RAM (`idata`). Buffertarna `rx_buf`, `tx_buf` och `holding_regs` är därför placerade i den 1 KB stora XRAM-arean med nyckelordet `__xdata`.
* **Interrupt-länkning i SDCC:** Deklarationen `void USB_ISR(void) __interrupt(INT_NO_USB)` måste ligga kvar i `main.c` för att SDCC ska inkludera avbrottsvektorn i den kompilerade binären.
