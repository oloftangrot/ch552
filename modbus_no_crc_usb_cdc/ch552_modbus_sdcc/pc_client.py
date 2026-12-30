import time
from pymodbus.client import ModbusSerialClient
from pymodbus.framer import FramerType

# Byt ut "COM3" mot rätt port för din CH552 (t.ex. "/dev/ttyACM0" på Linux)
PORT = "COM3"

def main():
    client = ModbusSerialClient(
        port=PORT,
        framer=FramerType.SOCKET,  # MBAP-header utan CRC-16
        timeout=1.0
    )

    if not client.connect():
        print(f"Kunde inte öppna {PORT}")
        return

    print("Ansluten till CH552 via USB CDC (utan CRC)!")

    try:
        # 1. Läs register 0..5
        res = client.read_holding_registers(address=0, count=6, slave=1)
        if not res.isError():
            print("Läst:", res.registers)
        else:
            print("Läsfel:", res)

        # 2. Skriv värdet 42 till register 1
        print("Skriver 42 till register 1...")
        write_res = client.write_register(address=1, value=42, slave=1)
        if write_res.isError():
            print("Skrivfel:", write_res)

        time.sleep(0.1)

        # 3. Läs igen
        res = client.read_holding_registers(address=0, count=6, slave=1)
        if not res.isError():
            print("Efter skrivning:", res.registers)

    finally:
        client.close()

if __name__ == "__main__":
    main()
