JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
TARGET ?= microbit-wukong

.PHONY: all asm emit clean

all: microbit-wukong.S

asm: microbit-wukong.S

microbit-wukong.S: microbit-wukong.jbo
	$(JBOCC) --target $(TARGET) -S $< -o $@

emit: microbit-wukong.jbo
	$(JBOCC) --emit $<

clean:
	rm -f microbit-wukong.S microbit-wukong.o microbit-wukong.elf microbit-wukong.bin
