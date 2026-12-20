JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node

.PHONY: all run asm wasm run-wasm clean

all: logic

logic: logic.jbo
	$(JBOCC) $< -o $@

run: logic.jbo
	$(JBOCC) --run $<

asm: logic.S

logic.S: logic.jbo
	$(JBOCC) -S $< -o $@

wasm: logic.wasm

logic.wasm: logic.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: logic.wasm
	$(NODE) ../run.mjs $<

clean:
	rm -f logic logic.S logic.o logic.wasm
