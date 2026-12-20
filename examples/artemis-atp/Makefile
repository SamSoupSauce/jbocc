JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= artemis-atp

.PHONY: all asm emit clean

all: artemis-atp.S

asm: artemis-atp.S

artemis-atp.S: artemis-atp.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: artemis-atp.jbo
	$(JBOCC) --emit $<

clean:
	rm -f artemis-atp.S artemis-atp.o artemis-atp.elf artemis-atp.bin
