JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-s3-n16r8

.PHONY: all asm emit clean

all: esp32-s3-n16r8.S

asm: esp32-s3-n16r8.S

esp32-s3-n16r8.S: esp32-s3-n16r8.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-s3-n16r8.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-s3-n16r8.S esp32-s3-n16r8.o esp32-s3-n16r8.elf esp32-s3-n16r8.bin
