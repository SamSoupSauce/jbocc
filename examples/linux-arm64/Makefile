JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= linux-arm64

.PHONY: all asm emit clean

all: linux-arm64.S

asm: linux-arm64.S

linux-arm64.S: linux-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: linux-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f linux-arm64.S linux-arm64.o linux-arm64.elf linux-arm64.bin
