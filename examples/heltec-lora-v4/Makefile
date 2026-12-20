JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: heltec-lora-v4.bin

heltec-lora-v4.bin: heltec-lora-v4.jbo
	$(JBOCC) --target heltec-lora-v4 $< -o $@

asm: heltec-lora-v4.S

heltec-lora-v4.S: heltec-lora-v4.jbo
	$(JBOCC) --target heltec-lora-v4 -S $< -o $@

emit: heltec-lora-v4.jbo
	$(JBOCC) --emit $<

info: heltec-lora-v4.bin
	$(ESPTOOL) --chip esp32s3 image-info $<

flash: heltec-lora-v4.bin
	$(ESPTOOL) --chip esp32s3 --port $(PORT) write-flash 0x0 $<

clean:
	rm -f heltec-lora-v4.S heltec-lora-v4.o heltec-lora-v4.elf heltec-lora-v4.bin
