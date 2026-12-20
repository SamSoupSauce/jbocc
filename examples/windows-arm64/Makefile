JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= windows-arm64

.PHONY: all asm emit clean

all: windows-arm64.S

asm: windows-arm64.S

windows-arm64.S: windows-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: windows-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f windows-arm64.S windows-arm64.o windows-arm64.elf windows-arm64.bin
