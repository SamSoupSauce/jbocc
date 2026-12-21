JBOCC ?= ../../build/jbocc

all:
	$(JBOCC) methods.jbo -o methods

run:
	$(JBOCC) --run methods.jbo

asm:
	$(JBOCC) -S methods.jbo -o methods.S

run-wasm:
	$(JBOCC) --wasm methods.wasm methods.jbo
	node ../run.mjs methods.wasm

clean:
	rm -f methods methods.S methods.o methods.wasm
