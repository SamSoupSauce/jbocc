JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= an54lq-uat

.PHONY: all asm emit clean

all: an54lq-uat.S

asm: an54lq-uat.S

an54lq-uat.S: an54lq-uat.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: an54lq-uat.jbo
	$(JBOCC) --emit $<

clean:
	rm -f an54lq-uat.S an54lq-uat.o an54lq-uat.elf an54lq-uat.bin
