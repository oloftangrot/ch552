TARGET = ch552_modbus
CC = sdcc
OBJCOPY = objcopy

# CH552 har 16KB Flash (0x4000), 256B IRAM, 1KB XRAM (0x0400)
CFLAGS = -V -mmcs51 --model-small --xram-size 0x0400 --xram-loc 0x0000 --code-size 0x3800 -Iinclude

SRCS = main.c usb_cdc.c
RELS = $(SRCS:.c=.rel)

all: $(TARGET).bin

%.rel: %.c
	$(CC) -c $(CFLAGS) $< -o $@

$(TARGET).ihx: $(RELS)
	$(CC) $(CFLAGS) $(RELS) -o $(TARGET).ihx

$(TARGET).bin: $(TARGET).ihx
	$(OBJCOPY) -I ihex -O binary $(TARGET).ihx $(TARGET).bin

flash: $(TARGET).bin
	ch55xflasher -w $(TARGET).bin

clean:
	rm -f *.rel *.lst *.rst *.sym *.asm *.lk *.map *.mem *.ihx *.bin
