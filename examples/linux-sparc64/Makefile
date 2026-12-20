JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= linux-sparc64

.PHONY: all asm emit clean

all: linux-sparc64.S

asm: linux-sparc64.S

linux-sparc64.S: linux-sparc64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: linux-sparc64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f linux-sparc64.S linux-sparc64.o linux-sparc64.elf linux-sparc64.bin
