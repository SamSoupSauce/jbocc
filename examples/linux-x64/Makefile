JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= linux-x64

.PHONY: all asm emit clean

all: linux-x64.S

asm: linux-x64.S

linux-x64.S: linux-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: linux-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f linux-x64.S linux-x64.o linux-x64.elf linux-x64.bin
