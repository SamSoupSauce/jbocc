JBOCC ?= $(if $(wildcard ../../build/jbocc),../../build/jbocc,jbocc)

.PHONY: all run asm emit clean

all: map-demo

map-demo: map.jbo
	$(JBOCC) $< -o $@

run: map.jbo
	$(JBOCC) --run $<

asm: map.S

map.S: map.jbo
	$(JBOCC) -S $< -o $@

emit: map.jbo
	$(JBOCC) --emit $<

clean:
	rm -f map-demo map.S map.o
