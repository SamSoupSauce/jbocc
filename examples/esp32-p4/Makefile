JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-p4

.PHONY: all asm emit clean

all: esp32-p4.S

asm: esp32-p4.S

esp32-p4.S: esp32-p4.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-p4.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-p4.S esp32-p4.o esp32-p4.elf esp32-p4.bin
