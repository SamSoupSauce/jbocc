JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-d1-mini
CHIP ?= esp32
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: microsd.bin

microsd.bin: microsd.jbo
	$(JBOCC) --target $(TARGET) $< -o $@

asm: microsd.S

microsd.S: microsd.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: microsd.jbo
	$(JBOCC) --emit $<

info: microsd.bin
	$(ESPTOOL) --chip $(CHIP) image-info $<

flash: microsd.bin
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) write-flash 0x0 $<

clean:
	rm -f microsd.S microsd.o microsd.elf microsd.bin
