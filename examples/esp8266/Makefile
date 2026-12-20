JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp8266

.PHONY: all asm emit clean

all: esp8266.S

asm: esp8266.S

esp8266.S: esp8266.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp8266.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp8266.S esp8266.o esp8266.elf esp8266.bin
