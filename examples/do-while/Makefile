JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: do-while-demo

do-while-demo: do-while.jbo
	$(JBOCC) $< -o $@

run: do-while.jbo
	$(JBOCC) --run $<

asm: do-while.S

do-while.S: do-while.jbo
	$(JBOCC) -S $< -o $@

emit: do-while.jbo
	$(JBOCC) --emit $<

clean:
	rm -f do-while-demo do-while.S do-while.o
