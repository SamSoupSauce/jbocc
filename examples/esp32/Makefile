JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32

.PHONY: all asm emit clean

all: esp32.S

asm: esp32.S

esp32.S: esp32.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32.S esp32.o esp32.elf esp32.bin
