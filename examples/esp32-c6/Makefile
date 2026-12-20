JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-c6

.PHONY: all asm emit clean

all: esp32-c6.S

asm: esp32-c6.S

esp32-c6.S: esp32-c6.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-c6.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-c6.S esp32-c6.o esp32-c6.elf esp32-c6.bin
