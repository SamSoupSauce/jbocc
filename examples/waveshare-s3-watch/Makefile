JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= waveshare-s3-watch

.PHONY: all asm emit clean

all: waveshare-s3-watch.S

asm: waveshare-s3-watch.S

waveshare-s3-watch.S: waveshare-s3-watch.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: waveshare-s3-watch.jbo
	$(JBOCC) --emit $<

clean:
	rm -f waveshare-s3-watch.S waveshare-s3-watch.o waveshare-s3-watch.elf waveshare-s3-watch.bin
