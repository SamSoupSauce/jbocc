JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= nucleo-l010rb

.PHONY: all asm emit clean

all: nucleo-l010rb.S

asm: nucleo-l010rb.S

nucleo-l010rb.S: nucleo-l010rb.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: nucleo-l010rb.jbo
	$(JBOCC) --emit $<

clean:
	rm -f nucleo-l010rb.S nucleo-l010rb.o nucleo-l010rb.elf nucleo-l010rb.bin
