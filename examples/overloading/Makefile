JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: overloading-demo

overloading-demo: overloading.jbo
	$(JBOCC) $< -o $@

run: overloading.jbo
	$(JBOCC) --run $<

asm: overloading.S

overloading.S: overloading.jbo
	$(JBOCC) -S $< -o $@

emit: overloading.jbo
	$(JBOCC) --emit $<

clean:
	rm -f overloading-demo overloading.S overloading.o
