JBOCC ?= ../../build/jbocc

all:
	$(JBOCC) package.jbo -o package

run:
	$(JBOCC) --run package.jbo

asm:
	$(JBOCC) -S package.jbo -o package.S

run-wasm:
	$(JBOCC) --wasm package.wasm package.jbo
	node ../run.mjs package.wasm

clean:
	rm -f package package.S package.o package.wasm
