JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-c6
CHIP := $(subst -,,$(TARGET))
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: display.bin

display.bin: display.jbo
	$(JBOCC) --target $(TARGET) $< -o $@

asm: display.S

display.S: display.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: display.jbo
	$(JBOCC) --emit $<

info: display.bin
	$(ESPTOOL) --chip $(CHIP) image-info $<

flash: display.bin
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) write-flash 0x0 $<

clean:
	rm -f display.S display.o display.elf display.bin
