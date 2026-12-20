JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rp2350-matrix

.PHONY: all asm emit clean

all: rp2350-matrix.S

asm: rp2350-matrix.S

rp2350-matrix.S: rp2350-matrix.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rp2350-matrix.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rp2350-matrix.S rp2350-matrix.o rp2350-matrix.elf rp2350-matrix.bin
