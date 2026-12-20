JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= m5stack-nanoc6

.PHONY: all asm emit clean

all: m5stack-nanoc6.S

asm: m5stack-nanoc6.S

m5stack-nanoc6.S: m5stack-nanoc6.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: m5stack-nanoc6.jbo
	$(JBOCC) --emit $<

clean:
	rm -f m5stack-nanoc6.S m5stack-nanoc6.o m5stack-nanoc6.elf m5stack-nanoc6.bin
