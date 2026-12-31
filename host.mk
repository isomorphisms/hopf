ifeq ($(strip $(ICK_CC)),)
$(error Pass the qualified ICK host compiler as ICK_CC)
endif

COMMON := -std=c17 -O2 -Wall -Wextra -Werror -fno-link-libatomic -I.rough/src
HEADERS := controls.h glyphs.h mesh.h link.h .rough/src/rotation.h
.DELETE_ON_ERROR:
.PHONY: test

test: build/host/check build/host/preview build/shaders/hopf.frag
	build/host/check
	cd build/host && ./preview ../shaders/hopf.frag

build/host/check: check.c $(HEADERS) host.mk
	mkdir -p $(@D)
	"$(ICK_CC)" $(COMMON) $< -lm -o $@

build/host/preview: preview.c $(HEADERS) render.h benchmark.h host.mk
	mkdir -p $(@D)
	"$(ICK_CC)" $(COMMON) $< -lm -lEGL -lGLESv2 -o $@
