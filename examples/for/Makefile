JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: for-demo

for-demo: for.jbo
	$(JBOCC) $< -o $@

run: for.jbo
	$(JBOCC) --run $<

asm: for.S

for.S: for.jbo
	$(JBOCC) -S $< -o $@

emit: for.jbo
	$(JBOCC) --emit $<

clean:
	rm -f for-demo for.S for.o
