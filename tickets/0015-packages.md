# Resolve external library sources and release runtime resources

Phase 1 of a downstream library's 1.0 plan, paired with its ticket 0001 (packages).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

Local package roots, named outputs, pointer returns and dynamic interning.

## Remaining work

Load a pinned transitive dependency from the package cache and detect cycles. Stress repeated load and teardown under a leak checker.

## Acceptance

A separate project imports the package twice and runs without duplicate declarations.
