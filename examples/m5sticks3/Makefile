JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= m5sticks3

.PHONY: all asm emit clean

all: m5sticks3.S

asm: m5sticks3.S

m5sticks3.S: m5sticks3.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: m5sticks3.jbo
	$(JBOCC) --emit $<

clean:
	rm -f m5sticks3.S m5sticks3.o m5sticks3.elf m5sticks3.bin
