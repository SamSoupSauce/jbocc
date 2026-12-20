JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= uno-r3

.PHONY: all asm emit clean

all: uno-r3.S

asm: uno-r3.S

uno-r3.S: uno-r3.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: uno-r3.jbo
	$(JBOCC) --emit $<

clean:
	rm -f uno-r3.S uno-r3.o uno-r3.elf uno-r3.bin
