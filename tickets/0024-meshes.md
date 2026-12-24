# Render and pick 3D geometry

Phase 10 of a downstream library's 1.0 plan, paired with its ticket 0010 (meshes).

Keep platform bridges and optional dependency loading in jbocc. Add a regression for the compiler or host ABI.

## Current coverage

Cube, normals, textured lighting and a movable view.

## Remaining work

Add indexed layouts, other primitives, material parameters, bounds and picking.

## Acceptance

Verify depth, lighting, ray selection and a subsequent UI pass in Mixed Rendering.
