JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= teensy41

.PHONY: all asm emit clean

all: teensy41.S

asm: teensy41.S

teensy41.S: teensy41.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: teensy41.jbo
	$(JBOCC) --emit $<

clean:
	rm -f teensy41.S teensy41.o teensy41.elf teensy41.bin
