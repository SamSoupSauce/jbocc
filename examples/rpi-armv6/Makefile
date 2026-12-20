JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rpi-armv6

.PHONY: all asm emit clean

all: rpi-armv6.S

asm: rpi-armv6.S

rpi-armv6.S: rpi-armv6.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rpi-armv6.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rpi-armv6.S rpi-armv6.o rpi-armv6.elf rpi-armv6.bin
