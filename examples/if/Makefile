JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: if-demo

if-demo: if.jbo
	$(JBOCC) $< -o $@

run: if.jbo
	$(JBOCC) --run $<

asm: if.S

if.S: if.jbo
	$(JBOCC) -S $< -o $@

emit: if.jbo
	$(JBOCC) --emit $<

clean:
	rm -f if-demo if.S if.o
