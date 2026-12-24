# Qualify Android, Windows and macOS

Phase 12 of a downstream library's 1.0 plan, paired with its ticket 0012 (platforms).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

No physical device results yet.

## Remaining work

Implement native Android lifecycle/input and platform library selection. Exercise real devices and record OS, driver and hardware.

## Acceptance

All eight demos and both original triangles pass the per-platform matrix with documented exceptions.
