JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: cam.bin

cam.bin: cam.jbo
	$(JBOCC) --target esp32-s3 $< -o $@

asm: cam.S

cam.S: cam.jbo
	$(JBOCC) --target esp32-s3 -S $< -o $@

emit: cam.jbo
	$(JBOCC) --emit $<

info: cam.bin
	$(ESPTOOL) --chip esp32s3 image-info $<

flash: cam.bin
	$(ESPTOOL) --chip esp32s3 --port $(PORT) write-flash 0x0 $<

clean:
	rm -f cam.S cam.o cam.elf cam.bin
