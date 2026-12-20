JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node
TARGET ?= esp32-c3
CHIP := $(subst -,,$(TARGET))
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all run run-english asm wasm run-wasm esp32-c3 esp32-c6 esp32-s3 flash clean

all: print

print: print.jbo
	$(JBOCC) $< -o $@

print-english: print.jbo
	$(JBOCC) -e $< -o $@

run: print.jbo
	$(JBOCC) --run $<

run-english: print.jbo
	$(JBOCC) --run -e $<

asm: print.S

print.S: print.jbo
	$(JBOCC) -S $< -o $@

wasm: print.wasm

print.wasm: print.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: print.wasm
	$(NODE) ../run.mjs $<

esp32-c3: print.bin

print.bin: print.jbo
	$(JBOCC) --target esp32-c3 $< -o $@

esp32-c6: print-c6.bin

print-c6.bin: print.jbo
	$(JBOCC) --target esp32-c6 $< -o $@

esp32-s3: print-s3.bin

print-s3.bin: print.jbo
	$(JBOCC) --target esp32-s3 $< -o $@

flash: $(if $(filter esp32-s3,$(TARGET)),print-s3.bin,$(if $(filter esp32-c6,$(TARGET)),print-c6.bin,print.bin))
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) write-flash 0x0 $<

clean:
	rm -f print print-english print.S print.o print.wasm print.elf print.bin print-c6.bin print-s3.bin
