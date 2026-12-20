JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= linkstar-h68k-v2

.PHONY: all asm emit clean

all: linkstar-h68k-v2.S

asm: linkstar-h68k-v2.S

linkstar-h68k-v2.S: linkstar-h68k-v2.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: linkstar-h68k-v2.jbo
	$(JBOCC) --emit $<

clean:
	rm -f linkstar-h68k-v2.S linkstar-h68k-v2.o linkstar-h68k-v2.elf linkstar-h68k-v2.bin
