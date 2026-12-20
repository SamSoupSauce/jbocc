JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= nrf54l15-dk

.PHONY: all asm emit clean

all: nrf54l15-dk.S

asm: nrf54l15-dk.S

nrf54l15-dk.S: nrf54l15-dk.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: nrf54l15-dk.jbo
	$(JBOCC) --emit $<

clean:
	rm -f nrf54l15-dk.S nrf54l15-dk.o nrf54l15-dk.elf nrf54l15-dk.bin
