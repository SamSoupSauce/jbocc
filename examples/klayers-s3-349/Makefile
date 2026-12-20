JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= klayers-s3-349

.PHONY: all asm emit clean

all: klayers-s3-349.S

asm: klayers-s3-349.S

klayers-s3-349.S: klayers-s3-349.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: klayers-s3-349.jbo
	$(JBOCC) --emit $<

clean:
	rm -f klayers-s3-349.S klayers-s3-349.o klayers-s3-349.elf klayers-s3-349.bin
