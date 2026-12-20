JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= uno-q-mpu

.PHONY: all asm emit clean

all: uno-q-mpu.S

asm: uno-q-mpu.S

uno-q-mpu.S: uno-q-mpu.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: uno-q-mpu.jbo
	$(JBOCC) --emit $<

clean:
	rm -f uno-q-mpu.S uno-q-mpu.o uno-q-mpu.elf uno-q-mpu.bin
