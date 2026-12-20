JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-c3
CHIP := $(subst -,,$(TARGET))
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: blink.bin

blink.bin: blink.jbo
	$(JBOCC) --target $(TARGET) $< -o $@

asm: blink.S

blink.S: blink.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: blink.jbo
	$(JBOCC) --emit $<

info: blink.bin
	$(ESPTOOL) --chip $(CHIP) image-info $<

flash: blink.bin
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) write-flash 0x0 $<

clean:
	rm -f blink.S blink.o blink.elf blink.bin
