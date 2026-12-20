JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rpi-arm64

.PHONY: all asm emit clean

all: rpi-arm64.S

asm: rpi-arm64.S

rpi-arm64.S: rpi-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rpi-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rpi-arm64.S rpi-arm64.o rpi-arm64.elf rpi-arm64.bin
