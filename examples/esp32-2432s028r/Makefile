JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-2432s028r

.PHONY: all asm emit clean

all: esp32-2432s028r.S

asm: esp32-2432s028r.S

esp32-2432s028r.S: esp32-2432s028r.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-2432s028r.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-2432s028r.S esp32-2432s028r.o esp32-2432s028r.elf esp32-2432s028r.bin
