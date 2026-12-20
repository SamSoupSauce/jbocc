JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= recomputer-j4012-super

.PHONY: all asm emit clean

all: recomputer-j4012-super.S

asm: recomputer-j4012-super.S

recomputer-j4012-super.S: recomputer-j4012-super.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: recomputer-j4012-super.jbo
	$(JBOCC) --emit $<

clean:
	rm -f recomputer-j4012-super.S recomputer-j4012-super.o recomputer-j4012-super.elf recomputer-j4012-super.bin
