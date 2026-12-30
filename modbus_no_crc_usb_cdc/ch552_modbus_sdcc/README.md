# CH552 Modbus över USB CDC (utan CRC) – SDCC & PyModbus

Detta projekt implementerar Modbus-kommunikation mellan en **WCH CH552** (skriven i ren C för SDCC) och en PC med **PyModbus** över USB CDC (virtuell COM-port). Genom att använda MBAP-paketering (`FramerType.SOCKET`) undviks onödig CRC-16-overhead eftersom USB-protokollet redan har inbyggd felkontroll.

## Projektstruktur

- `main.c` – Huvudprogram och Modbus-parser (stödjer funktionskod `0x03` Read Holding Registers och `0x06` Write Single Register).
- `usb_cdc.c` & `usb_cdc.h` – USB CDC-stack, deskriptorer och avbrottshantering för CH552.
- `Makefile` – Byggskript för `sdcc`, `objcopy` och `ch55xflasher`.
- `pc_client.py` – Testskript i Python med PyModbus.

## Paketformat (MBAP utan CRC)

| Byte-index | Fält | Längd | Beskrivning |
| :--- | :--- | :--- | :--- |
| 0–1 | Transaction ID | 2 bytes | Kopieras direkt från förfrågan till svaret |
| 2–3 | Protocol ID | 2 bytes | Alltid `0x00, 0x00` |
| 4–5 | Length | 2 bytes | Antal efterföljande bytes (Big Endian) |
| 6 | Unit ID (Slave) | 1 byte | Enhets-ID (`1`) |
| 7 | Function Code | 1 byte | `0x03` (läs) eller `0x06` (skriv) |
| 8+ | Data | N bytes | Registeradress, antal eller värden |

## Kompilering och flashning (CH552)

1. **Förbered headers:** Ladda ner header-filerna (`ch554.h`, `ch554_usb.h`, `debug.h`) från `Blinkinlabs/ch554_sdcc` på GitHub och placera dem i en undermapp som heter `include/`.
2. **Kompilera:** Kör `make` i terminalen för att generera `ch552_modbus.bin`.
3. **Flasha:** Sätt din CH552 i bootloader-läge och kör `make flash` (kräver `ch55xflasher`) eller ladda upp `ch552_modbus.bin` via WCHISPTool.

## Köra Python-klienten (PC)

1. Installera PyModbus med seriellt stöd:
   ```bash
   pip install pymodbus[serial]
   ```
2. Ändra `PORT = "COM3"` i `pc_client.py` till rätt COM-port (t.ex. `/dev/ttyACM0` på Linux).
3. Kör skriptet:
   ```bash
   python pc_client.py
   ```
