JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-devkitc-32

.PHONY: all asm emit clean

all: esp32-devkitc-32.S

asm: esp32-devkitc-32.S

esp32-devkitc-32.S: esp32-devkitc-32.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-devkitc-32.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-devkitc-32.S esp32-devkitc-32.o esp32-devkitc-32.elf esp32-devkitc-32.bin
