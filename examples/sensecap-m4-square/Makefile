JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= sensecap-m4-square

.PHONY: all asm emit clean

all: sensecap-m4-square.S

asm: sensecap-m4-square.S

sensecap-m4-square.S: sensecap-m4-square.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: sensecap-m4-square.jbo
	$(JBOCC) --emit $<

clean:
	rm -f sensecap-m4-square.S sensecap-m4-square.o sensecap-m4-square.elf sensecap-m4-square.bin
