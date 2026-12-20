JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rp2350-geek

.PHONY: all asm emit clean

all: rp2350-geek.S

asm: rp2350-geek.S

rp2350-geek.S: rp2350-geek.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rp2350-geek.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rp2350-geek.S rp2350-geek.o rp2350-geek.elf rp2350-geek.bin
