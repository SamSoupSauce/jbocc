JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= teensy2pp

.PHONY: all asm emit clean

all: teensy2pp.S

asm: teensy2pp.S

teensy2pp.S: teensy2pp.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: teensy2pp.jbo
	$(JBOCC) --emit $<

clean:
	rm -f teensy2pp.S teensy2pp.o teensy2pp.elf teensy2pp.bin
