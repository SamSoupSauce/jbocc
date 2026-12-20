JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node

.PHONY: all run asm wasm run-wasm clean

all: scope

scope: scope.jbo
	$(JBOCC) $< -o $@

run: scope.jbo
	$(JBOCC) --run $<

asm: scope.S

scope.S: scope.jbo
	$(JBOCC) -S $< -o $@

wasm: scope.wasm

scope.wasm: scope.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: scope.wasm
	$(NODE) ../run.mjs $<

clean:
	rm -f scope scope.S scope.o scope.wasm
