JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= recomputer-j4012

.PHONY: all asm emit clean

all: recomputer-j4012.S

asm: recomputer-j4012.S

recomputer-j4012.S: recomputer-j4012.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: recomputer-j4012.jbo
	$(JBOCC) --emit $<

clean:
	rm -f recomputer-j4012.S recomputer-j4012.o recomputer-j4012.elf recomputer-j4012.bin
