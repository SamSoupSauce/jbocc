JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= linux-riscv

.PHONY: all asm emit clean

all: linux-riscv.S

asm: linux-riscv.S

linux-riscv.S: linux-riscv.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: linux-riscv.jbo
	$(JBOCC) --emit $<

clean:
	rm -f linux-riscv.S linux-riscv.o linux-riscv.elf linux-riscv.bin
