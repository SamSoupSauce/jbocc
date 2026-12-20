JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= rak4631

.PHONY: all asm emit clean

all: rak4631.S

asm: rak4631.S

rak4631.S: rak4631.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: rak4631.jbo
	$(JBOCC) --emit $<

clean:
	rm -f rak4631.S rak4631.o rak4631.elf rak4631.bin
