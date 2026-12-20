JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp8266-d1-mini

.PHONY: all asm emit clean

all: esp8266-d1-mini.S

asm: esp8266-d1-mini.S

esp8266-d1-mini.S: esp8266-d1-mini.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp8266-d1-mini.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp8266-d1-mini.S esp8266-d1-mini.o esp8266-d1-mini.elf esp8266-d1-mini.bin
