JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= adf4351-rf

.PHONY: all asm emit clean

all: adf4351-rf.S

asm: adf4351-rf.S

adf4351-rf.S: adf4351-rf.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: adf4351-rf.jbo
	$(JBOCC) --emit $<

clean:
	rm -f adf4351-rf.S adf4351-rf.o adf4351-rf.elf adf4351-rf.bin
