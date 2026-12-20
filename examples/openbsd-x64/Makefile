JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= openbsd-x64

.PHONY: all asm emit clean

all: openbsd-x64.S

asm: openbsd-x64.S

openbsd-x64.S: openbsd-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: openbsd-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f openbsd-x64.S openbsd-x64.o openbsd-x64.elf openbsd-x64.bin
