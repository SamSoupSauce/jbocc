JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= nano-esp32

.PHONY: all asm emit clean

all: nano-esp32.S

asm: nano-esp32.S

nano-esp32.S: nano-esp32.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: nano-esp32.jbo
	$(JBOCC) --emit $<

clean:
	rm -f nano-esp32.S nano-esp32.o nano-esp32.elf nano-esp32.bin
