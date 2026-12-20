JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-devkitc-32
CHIP ?= esp32
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: t-radar.bin

t-radar.bin: t-radar.jbo
	$(JBOCC) --target $(TARGET) $< -o $@

asm: t-radar.S

t-radar.S: t-radar.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: t-radar.jbo
	$(JBOCC) --emit $<

info: t-radar.bin
	$(ESPTOOL) --chip $(CHIP) image-info $<

flash: t-radar.bin
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) write-flash 0x0 $<

clean:
	rm -f t-radar.S t-radar.o t-radar.elf t-radar.bin
