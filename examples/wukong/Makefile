JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all asm emit clean

all: wukong.elf

wukong.elf: wukong.jbo
	$(JBOCC) --target microbit-wukong $< -o $@

asm: wukong.S

wukong.S: wukong.jbo
	$(JBOCC) --target microbit-wukong -S $< -o $@

emit: wukong.jbo
	$(JBOCC) --emit $<

clean:
	rm -f wukong.S wukong.o wukong.elf
