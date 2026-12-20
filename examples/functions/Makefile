JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)
NODE ?= node

.PHONY: all run asm wasm run-wasm clean

all: functions

functions: functions.jbo
	$(JBOCC) $< -o $@

run: functions.jbo
	$(JBOCC) --run $<

asm: functions.S

functions.S: functions.jbo
	$(JBOCC) -S $< -o $@

wasm: functions.wasm

functions.wasm: functions.jbo
	$(JBOCC) --wasm $@ $<

run-wasm: functions.wasm
	$(NODE) ../run.mjs $<

clean:
	rm -f functions functions.S functions.o functions.wasm
