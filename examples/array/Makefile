JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: array-demo

array-demo: array.jbo
	$(JBOCC) $< -o $@

run: array.jbo
	$(JBOCC) --run $<

asm: array.S

array.S: array.jbo
	$(JBOCC) -S $< -o $@

emit: array.jbo
	$(JBOCC) --emit $<

clean:
	rm -f array-demo array.S array.o
