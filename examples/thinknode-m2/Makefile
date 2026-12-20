JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= thinknode-m2

.PHONY: all asm emit clean

all: thinknode-m2.S

asm: thinknode-m2.S

thinknode-m2.S: thinknode-m2.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: thinknode-m2.jbo
	$(JBOCC) --emit $<

clean:
	rm -f thinknode-m2.S thinknode-m2.o thinknode-m2.elf thinknode-m2.bin
