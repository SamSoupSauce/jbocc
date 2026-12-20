JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= windows-x64

.PHONY: all asm emit clean

all: windows-x64.S

asm: windows-x64.S

windows-x64.S: windows-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: windows-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f windows-x64.S windows-x64.o windows-x64.elf windows-x64.bin
