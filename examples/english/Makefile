JBOCC ?= ../../build/jbocc

all:
	$(JBOCC) -il en english.jbo -o english

run:
	$(JBOCC) --run -il en english.jbo

asm:
	$(JBOCC) -S -il en english.jbo -o english.S

run-wasm:
	$(JBOCC) --wasm english.wasm -il en english.jbo
	node ../run.mjs english.wasm

clean:
	rm -f english english.S english.o english.wasm
