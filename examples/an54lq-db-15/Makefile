JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= an54lq-db-15

.PHONY: all asm emit clean

all: an54lq-db-15.S

asm: an54lq-db-15.S

an54lq-db-15.S: an54lq-db-15.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: an54lq-db-15.jbo
	$(JBOCC) --emit $<

clean:
	rm -f an54lq-db-15.S an54lq-db-15.o an54lq-db-15.elf an54lq-db-15.bin
