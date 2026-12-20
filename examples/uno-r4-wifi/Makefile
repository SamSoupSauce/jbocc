JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= uno-r4-wifi

.PHONY: all asm emit clean

all: uno-r4-wifi.S

asm: uno-r4-wifi.S

uno-r4-wifi.S: uno-r4-wifi.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: uno-r4-wifi.jbo
	$(JBOCC) --emit $<

clean:
	rm -f uno-r4-wifi.S uno-r4-wifi.o uno-r4-wifi.elf uno-r4-wifi.bin
