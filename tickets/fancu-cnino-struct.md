# `cnino <struct> <var>.` fails inside `fancu` bodies

**Observed in:** `../compiler/build/jbo --run`

## Reproduction
```jbo
stura .node
    ckaji .id klesi du u32.
fanmo stura.

fancu .make_node sepi .id du namcu jalge .node gasnu
    cnino .node res.
    res.id = .id.
    xruti res.
fanmo fancu
```

## Actual
`line 6: expected 'liste' after 'cnino' in array constructor`

## Expected
`cnino .node res.` should construct a struct instance inside `fancu` just as it does at top-level and inside `pamei`.
