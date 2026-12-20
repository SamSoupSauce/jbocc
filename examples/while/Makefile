JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: while-demo

while-demo: while.jbo
	$(JBOCC) $< -o $@

run: while.jbo
	$(JBOCC) --run $<

asm: while.S

while.S: while.jbo
	$(JBOCC) -S $< -o $@

emit: while.jbo
	$(JBOCC) --emit $<

clean:
	rm -f while-demo while.S while.o
