JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= netbsd-arm64

.PHONY: all asm emit clean

all: netbsd-arm64.S

asm: netbsd-arm64.S

netbsd-arm64.S: netbsd-arm64.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: netbsd-arm64.jbo
	$(JBOCC) --emit $<

clean:
	rm -f netbsd-arm64.S netbsd-arm64.o netbsd-arm64.elf netbsd-arm64.bin
