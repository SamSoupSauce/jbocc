JBOCC ?= ../../build/jbocc

all:
	$(JBOCC) types.jbo -o types

run:
	$(JBOCC) --run types.jbo

asm:
	$(JBOCC) -S types.jbo -o types.S

run-wasm:
	$(JBOCC) --wasm types.wasm types.jbo
	node ../run.mjs types.wasm

clean:
	rm -f types types.S types.o types.wasm
