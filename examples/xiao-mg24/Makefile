JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= xiao-mg24

.PHONY: all asm emit clean

all: xiao-mg24.S

asm: xiao-mg24.S

xiao-mg24.S: xiao-mg24.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: xiao-mg24.jbo
	$(JBOCC) --emit $<

clean:
	rm -f xiao-mg24.S xiao-mg24.o xiao-mg24.elf xiao-mg24.bin
