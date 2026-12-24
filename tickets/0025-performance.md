# Qualify Linux, EGL and WebGL

Phase 11 of a downstream library's 1.0 plan, paired with its ticket 0011 (performance).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

Surfaceless EGL readback and standalone examples.

## Remaining work

Record CPU, GPU, driver, interpreter overhead, memory, frame times and draw calls at 1080p. Test context restoration and repeat in a real browser.

## Acceptance

Sustain 60 FPS on named desktop hardware, publish separate browser results and document public APIs.
