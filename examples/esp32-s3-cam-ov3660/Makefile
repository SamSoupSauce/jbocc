JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= esp32-s3-cam-ov3660

.PHONY: all asm emit clean

all: esp32-s3-cam-ov3660.S

asm: esp32-s3-cam-ov3660.S

esp32-s3-cam-ov3660.S: esp32-s3-cam-ov3660.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: esp32-s3-cam-ov3660.jbo
	$(JBOCC) --emit $<

clean:
	rm -f esp32-s3-cam-ov3660.S esp32-s3-cam-ov3660.o esp32-s3-cam-ov3660.elf esp32-s3-cam-ov3660.bin
