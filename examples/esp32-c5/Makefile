JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-c5

.PHONY: all asm emit clean

all: esp32-c5.S

asm: esp32-c5.S

esp32-c5.S: esp32-c5.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-c5.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-c5.S esp32-c5.o esp32-c5.elf esp32-c5.bin
