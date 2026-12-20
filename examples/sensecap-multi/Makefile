JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= sensecap-multi

.PHONY: all asm emit clean

all: sensecap-multi.S

asm: sensecap-multi.S

sensecap-multi.S: sensecap-multi.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: sensecap-multi.jbo
	$(JBOCC) --emit $<

clean:
	rm -f sensecap-multi.S sensecap-multi.o sensecap-multi.elf sensecap-multi.bin
