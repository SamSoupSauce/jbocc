# Expose `fancu` metadata reflection for tool discovery

**Requested by:** `commune` (TICKET-0008)

## Objective
Allow JBO programs to inspect metadata of defined `fancu` functions at compile-time or runtime so tools can be auto-discovered without duplicate handwritten metadata structs.

## Required Metadata
- Unique function identifier
- Human-readable description / docstring
- Argument names
- Argument types
- Return type
