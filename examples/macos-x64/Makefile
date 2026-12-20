JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= macos-x64

.PHONY: all asm emit clean

all: macos-x64.S

asm: macos-x64.S

macos-x64.S: macos-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: macos-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f macos-x64.S macos-x64.o macos-x64.elf macos-x64.bin
