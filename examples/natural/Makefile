JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node

.PHONY: all run asm wasm run-wasm clean

all: natural

natural: natural.jbo
	$(JBOCC) $< -o $@

run: natural.jbo
	$(JBOCC) --run $<

asm: natural.S

natural.S: natural.jbo
	$(JBOCC) -S $< -o $@

wasm: natural.wasm

natural.wasm: natural.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: natural.wasm
	$(NODE) ../run.mjs $<

clean:
	rm -f natural natural.S natural.o natural.wasm
