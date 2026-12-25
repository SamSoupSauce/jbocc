# `ganai ... gi ... fanmo ganai.` fails inside `fancu` bodies

**Observed in:** `../compiler/build/jbo --run`

## Reproduction
```jbo
fancu .check sepi .x du namcu jalge namcu gasnu
    ganai .x > 5 gi
        xruti 1.
    fanmo ganai.
    xruti 0.
fanmo fancu
```

## Actual
`line 2: unexpected text in function body`

## Expected
`ganai ... gi ... fanmo ganai.` should be supported inside `fancu` bodies.
