JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all asm emit clean

all: uno-r4-matrix.elf

uno-r4-matrix.elf: uno-r4-matrix.jbo
	$(JBOCC) --target uno-r4-wifi $< -o $@

asm: uno-r4-matrix.S

uno-r4-matrix.S: uno-r4-matrix.jbo
	$(JBOCC) --target uno-r4-wifi -S $< -o $@

emit: uno-r4-matrix.jbo
	$(JBOCC) --emit $<

clean:
	rm -f uno-r4-matrix.S uno-r4-matrix.o uno-r4-matrix.elf
