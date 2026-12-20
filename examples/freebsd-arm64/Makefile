JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= freebsd-arm64

.PHONY: all asm emit clean

all: freebsd-arm64.S

asm: freebsd-arm64.S

freebsd-arm64.S: freebsd-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: freebsd-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f freebsd-arm64.S freebsd-arm64.o freebsd-arm64.elf freebsd-arm64.bin
