JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rp2040

.PHONY: all asm emit clean

all: rp2040.S

asm: rp2040.S

rp2040.S: rp2040.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rp2040.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rp2040.S rp2040.o rp2040.elf rp2040.bin
