JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: list-demo

list-demo: list.jbo
	$(JBOCC) $< -o $@

run: list.jbo
	$(JBOCC) --run $<

asm: list.S

list.S: list.jbo
	$(JBOCC) -S $< -o $@

emit: list.jbo
	$(JBOCC) --emit $<

clean:
	rm -f list-demo list.S list.o
