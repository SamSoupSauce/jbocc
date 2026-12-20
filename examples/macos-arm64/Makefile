JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= macos-arm64

.PHONY: all asm emit clean

all: macos-arm64.S

asm: macos-arm64.S

macos-arm64.S: macos-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: macos-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f macos-arm64.S macos-arm64.o macos-arm64.elf macos-arm64.bin
