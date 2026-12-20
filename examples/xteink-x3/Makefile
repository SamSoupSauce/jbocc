JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= xteink-x3

.PHONY: all asm emit clean

all: xteink-x3.S

asm: xteink-x3.S

xteink-x3.S: xteink-x3.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: xteink-x3.jbo
	$(JBOCC) --emit $<

clean:
	rm -f xteink-x3.S xteink-x3.o xteink-x3.elf xteink-x3.bin
