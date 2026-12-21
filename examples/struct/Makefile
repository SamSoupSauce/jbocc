JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: struct-demo

struct-demo: struct.jbo
	$(JBOCC) $< -o $@

run: struct.jbo
	$(JBOCC) --run $<

asm: struct.S

struct.S: struct.jbo
	$(JBOCC) -S $< -o $@

emit: struct.jbo
	$(JBOCC) --emit $<

clean:
	rm -f struct-demo struct.S struct.o
