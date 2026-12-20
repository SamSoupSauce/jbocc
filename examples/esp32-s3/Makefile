JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-s3

.PHONY: all asm emit clean

all: esp32-s3.S

asm: esp32-s3.S

esp32-s3.S: esp32-s3.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-s3.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-s3.S esp32-s3.o esp32-s3.elf esp32-s3.bin
