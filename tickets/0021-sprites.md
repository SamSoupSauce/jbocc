# Batch drawing and sprites

Phase 7 of a downstream library's 1.0 plan, paired with its ticket 0007 (sprites).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

Explicit quad batches and a shader-animated 2048-sprite demo.

## Remaining work

Implement automatic flush, clipping, transforms, nine-slice and portable shape paths.

## Acceptance

Check draw order across texture changes and measure draw calls on the 1080p workload.
