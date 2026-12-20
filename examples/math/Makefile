JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node

.PHONY: all run asm wasm run-wasm clean

all: math

math: math.jbo
	$(JBOCC) $< -o $@

run: math.jbo
	$(JBOCC) --run $<

asm: math.S

math.S: math.jbo
	$(JBOCC) -S $< -o $@

wasm: math.wasm

math.wasm: math.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: math.wasm
	$(NODE) ../run.mjs $<

clean:
	rm -f math math.S math.o math.wasm
