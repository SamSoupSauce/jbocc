JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
ESPTOOL ?= esptool
PORT ?= /dev/ttyUSB0

.PHONY: all asm emit info flash clean

all: cam-ov3660.bin

cam-ov3660.bin: cam-ov3660.jbo
	$(JBOCC) --target esp32-s3-n16r8 $< -o $@

asm: cam-ov3660.S

cam-ov3660.S: cam-ov3660.jbo
	$(JBOCC) --target esp32-s3-n16r8 -S $< -o $@

emit: cam-ov3660.jbo
	$(JBOCC) --emit $<

info: cam-ov3660.bin
	$(ESPTOOL) --chip esp32s3 image-info $<

flash: cam-ov3660.bin
	$(ESPTOOL) --chip esp32s3 --port $(PORT) write-flash 0x0 $<

clean:
	rm -f cam-ov3660.S cam-ov3660.o cam-ov3660.elf cam-ov3660.bin
