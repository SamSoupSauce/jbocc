JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= klayers-p4-eth

.PHONY: all asm emit clean

all: klayers-p4-eth.S

asm: klayers-p4-eth.S

klayers-p4-eth.S: klayers-p4-eth.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: klayers-p4-eth.jbo
	$(JBOCC) --emit $<

clean:
	rm -f klayers-p4-eth.S klayers-p4-eth.o klayers-p4-eth.elf klayers-p4-eth.bin
