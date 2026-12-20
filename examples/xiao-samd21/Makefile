JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= xiao-samd21

.PHONY: all asm emit clean

all: xiao-samd21.S

asm: xiao-samd21.S

xiao-samd21.S: xiao-samd21.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: xiao-samd21.jbo
	$(JBOCC) --emit $<

clean:
	rm -f xiao-samd21.S xiao-samd21.o xiao-samd21.elf xiao-samd21.bin
