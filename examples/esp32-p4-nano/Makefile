JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-p4-nano

.PHONY: all asm emit clean

all: esp32-p4-nano.S

asm: esp32-p4-nano.S

esp32-p4-nano.S: esp32-p4-nano.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-p4-nano.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-p4-nano.S esp32-p4-nano.o esp32-p4-nano.elf esp32-p4-nano.bin
