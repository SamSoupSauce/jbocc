JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-c6-watch

.PHONY: all asm emit clean

all: esp32-c6-watch.S

asm: esp32-c6-watch.S

esp32-c6-watch.S: esp32-c6-watch.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-c6-watch.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-c6-watch.S esp32-c6-watch.o esp32-c6-watch.elf esp32-c6-watch.bin
