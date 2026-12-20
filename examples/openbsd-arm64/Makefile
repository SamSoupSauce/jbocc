JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= openbsd-arm64

.PHONY: all asm emit clean

all: openbsd-arm64.S

asm: openbsd-arm64.S

openbsd-arm64.S: openbsd-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: openbsd-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f openbsd-arm64.S openbsd-arm64.o openbsd-arm64.elf openbsd-arm64.bin
