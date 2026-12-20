JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= linux-ppc64le

.PHONY: all asm emit clean

all: linux-ppc64le.S

asm: linux-ppc64le.S

linux-ppc64le.S: linux-ppc64le.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: linux-ppc64le.jbo
	$(JBOCC) --emit $<

clean:
	rm -f linux-ppc64le.S linux-ppc64le.o linux-ppc64le.elf linux-ppc64le.bin
