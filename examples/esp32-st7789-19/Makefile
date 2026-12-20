JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-st7789-19

.PHONY: all asm emit clean

all: esp32-st7789-19.S

asm: esp32-st7789-19.S

esp32-st7789-19.S: esp32-st7789-19.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-st7789-19.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-st7789-19.S esp32-st7789-19.o esp32-st7789-19.elf esp32-st7789-19.bin
