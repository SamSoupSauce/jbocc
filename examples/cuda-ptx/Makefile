JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= cuda-ptx

.PHONY: all asm emit clean

all: cuda-ptx.S

asm: cuda-ptx.S

cuda-ptx.S: cuda-ptx.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: cuda-ptx.jbo
	$(JBOCC) --emit $<

clean:
	rm -f cuda-ptx.S cuda-ptx.o cuda-ptx.elf cuda-ptx.bin
