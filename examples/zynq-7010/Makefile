JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= zynq-7010

.PHONY: all asm emit clean

all: zynq-7010.S

asm: zynq-7010.S

zynq-7010.S: zynq-7010.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: zynq-7010.jbo
	$(JBOCC) --emit $<

clean:
	rm -f zynq-7010.S zynq-7010.o zynq-7010.elf zynq-7010.bin
