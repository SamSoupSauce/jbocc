JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= android-arm64

.PHONY: all asm emit clean

all: android-arm64.S

asm: android-arm64.S

android-arm64.S: android-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: android-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f android-arm64.S android-arm64.o android-arm64.elf android-arm64.bin
