MCU        = attiny25
PROGRAMMER = usbasp
CFLAGS     = -mmcu=$(MCU) -DF_CPU=1000000UL -Os -std=gnu11 -Wall -Wextra -flto

# lfuse 62: 8 MHz intern / 8 (Werkseinstellung)
# hfuse DD: Brown-out 2,7 V, RESET-Pin bleibt aktiv (RSTDISBL nicht programmiert)
FUSES = -U lfuse:w:0x62:m -U hfuse:w:0xDD:m -U efuse:w:0xFF:m

all: safety.hex

safety.elf: main.c safety_logic.h
	avr-gcc $(CFLAGS) -o $@ main.c
	avr-size $@

safety.hex: safety.elf
	avr-objcopy -O ihex -R .eeprom $< $@

flash: safety.hex
	avrdude -c $(PROGRAMMER) -p t25 -B 10 -U flash:w:safety.hex:i

fuses:
	avrdude -c $(PROGRAMMER) -p t25 -B 10 $(FUSES)

# Testet die fertige Firmware im Simulator (benoetigt simavr)
test: safety.elf
	gcc -O2 -Wall -o test/test_firmware test/test_firmware.c -lsimavr -lelf
	./test/test_firmware safety.elf

clean:
	rm -f safety.elf safety.hex test/test_firmware

.PHONY: all flash fuses test clean
