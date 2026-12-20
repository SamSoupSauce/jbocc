JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= android-x64

.PHONY: all asm emit clean

all: android-x64.S

asm: android-x64.S

android-x64.S: android-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: android-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f android-x64.S android-x64.o android-x64.elf android-x64.bin
