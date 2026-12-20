JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rp2350b-plus-w

.PHONY: all asm emit clean

all: rp2350b-plus-w.S

asm: rp2350b-plus-w.S

rp2350b-plus-w.S: rp2350b-plus-w.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rp2350b-plus-w.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rp2350b-plus-w.S rp2350b-plus-w.o rp2350b-plus-w.elf rp2350b-plus-w.bin
