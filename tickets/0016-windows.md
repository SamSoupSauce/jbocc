# Unify window lifecycle, timing and events

Phase 2 of a downstream library's 1.0 plan, paired with its ticket 0002 (windows).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

GLFW polling, callbacks, browser canvas and timing.

## Remaining work

Exercise focus, DPI, fullscreen and resizing on desktop and WebGL. Verify clipboard, Unicode and IME composition.

## Acceptance

Hello Window resizes and closes with Escape. Input tests preserve key repeats and scroll deltas.
