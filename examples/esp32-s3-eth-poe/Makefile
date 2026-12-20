JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-s3-eth-poe

.PHONY: all asm emit clean

all: esp32-s3-eth-poe.S

asm: esp32-s3-eth-poe.S

esp32-s3-eth-poe.S: esp32-s3-eth-poe.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-s3-eth-poe.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-s3-eth-poe.S esp32-s3-eth-poe.o esp32-s3-eth-poe.elf esp32-s3-eth-poe.bin
