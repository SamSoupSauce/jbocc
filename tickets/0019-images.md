# Support portable binary assets

Phase 5 of a downstream library's 1.0 plan, paired with its ticket 0005 (images).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

Byte and file helpers, RGBA uploads, Cairo PNG import and export.

## Remaining work

Support memory PNG decoding on native and WASM, texture atlases and cache eviction.

## Acceptance

Round-trip a translucent PNG and compare bytes after subregion updates and readback.
