JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= android-armv7

.PHONY: all asm emit clean

all: android-armv7.S

asm: android-armv7.S

android-armv7.S: android-armv7.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: android-armv7.jbo
	$(JBOCC) --emit $<

clean:
	rm -f android-armv7.S android-armv7.o android-armv7.elf android-armv7.bin
