JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= waveshare-s3-epaper

.PHONY: all asm emit clean

all: waveshare-s3-epaper.S

asm: waveshare-s3-epaper.S

waveshare-s3-epaper.S: waveshare-s3-epaper.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: waveshare-s3-epaper.jbo
	$(JBOCC) --emit $<

clean:
	rm -f waveshare-s3-epaper.S waveshare-s3-epaper.o waveshare-s3-epaper.elf waveshare-s3-epaper.bin
