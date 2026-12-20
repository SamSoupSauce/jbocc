JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= android-x86

.PHONY: all asm emit clean

all: android-x86.S

asm: android-x86.S

android-x86.S: android-x86.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: android-x86.jbo
	$(JBOCC) --emit $<

clean:
	rm -f android-x86.S android-x86.o android-x86.elf android-x86.bin
