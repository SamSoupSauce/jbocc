JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= netbsd-x64

.PHONY: all asm emit clean

all: netbsd-x64.S

asm: netbsd-x64.S

netbsd-x64.S: netbsd-x64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: netbsd-x64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f netbsd-x64.S netbsd-x64.o netbsd-x64.elf netbsd-x64.bin
