JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rpi-armv7

.PHONY: all asm emit clean

all: rpi-armv7.S

asm: rpi-armv7.S

rpi-armv7.S: rpi-armv7.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rpi-armv7.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rpi-armv7.S rpi-armv7.o rpi-armv7.elf rpi-armv7.bin
