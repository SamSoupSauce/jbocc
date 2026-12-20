JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node

.PHONY: all run asm wasm run-wasm clean

all: example

example: example.jbo
	$(JBOCC) $< -o $@

run: example.jbo
	$(JBOCC) --run $<

asm: example.S

example.S: example.jbo
	$(JBOCC) -S $< -o $@

wasm: example.wasm

example.wasm: example.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: example.wasm
	$(NODE) ../run.mjs $<

clean:
	rm -f example example.S example.o example.wasm
