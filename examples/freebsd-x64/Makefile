JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= freebsd-x64

.PHONY: all asm emit clean

all: freebsd-x64.S

asm: freebsd-x64.S

freebsd-x64.S: freebsd-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: freebsd-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f freebsd-x64.S freebsd-x64.o freebsd-x64.elf freebsd-x64.bin
