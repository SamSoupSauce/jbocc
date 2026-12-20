JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-c3

.PHONY: all asm emit clean

all: esp32-c3.S

asm: esp32-c3.S

esp32-c3.S: esp32-c3.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-c3.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-c3.S esp32-c3.o esp32-c3.elf esp32-c3.bin
