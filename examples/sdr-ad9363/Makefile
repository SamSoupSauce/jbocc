JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all asm emit clean

all: sdr-ad9363.elf

sdr-ad9363.elf: sdr-ad9363.jbo
	$(JBOCC) --target zynq-7010 $< -o $@

asm: sdr-ad9363.S

sdr-ad9363.S: sdr-ad9363.jbo
	$(JBOCC) --target zynq-7010 -S $< -o $@

emit: sdr-ad9363.jbo
	$(JBOCC) --emit $<

clean:
	rm -f sdr-ad9363.S sdr-ad9363.o sdr-ad9363.elf
