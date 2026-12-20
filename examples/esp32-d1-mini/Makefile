JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-d1-mini

.PHONY: all asm emit clean

all: esp32-d1-mini.S

asm: esp32-d1-mini.S

esp32-d1-mini.S: esp32-d1-mini.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-d1-mini.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-d1-mini.S esp32-d1-mini.o esp32-d1-mini.elf esp32-d1-mini.bin
