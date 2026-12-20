JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= uno-q-mcu

.PHONY: all asm emit clean

all: uno-q-mcu.S

asm: uno-q-mcu.S

uno-q-mcu.S: uno-q-mcu.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: uno-q-mcu.jbo
	$(JBOCC) --emit $<

clean:
	rm -f uno-q-mcu.S uno-q-mcu.o uno-q-mcu.elf uno-q-mcu.bin
