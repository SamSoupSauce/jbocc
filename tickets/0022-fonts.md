# Shape and render text

Phase 8 of a downstream library's 1.0 plan, paired with its ticket 0008 (fonts).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

PangoCairo layout, UTF-8, bidi, metrics and hit-testing bindings on Linux.

## Remaining work

Add font memory loading, dynamic glyph atlases, fallback, and WASM typography dependencies.

## Acceptance

Compare Arabic, Hebrew and ligature layout, line breaks and caret positions in Typography Gallery.
