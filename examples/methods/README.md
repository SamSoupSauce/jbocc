# Methods (`pe` and `gasnu ... fi`)

Demonstrates natural-language method definitions and calls introduced in **v0.5.1**:

- Define methods on any struct or formal primitive type with `fancu .name(args) pe <type> <ret_type> gasnu ... fanmo fancu.`
- Call methods on an instance or value with `gasnu .name(args) fi <receiver>.`
- Inside a method body, `sevzi` aliases the receiver directly — mutations to `sevzi.<field>` persist in place.
- Methods defined on `vasru` template structs are automatically inherited by composing structs.

## Run

```sh
jbocc --run methods.jbo
```

Expected output:

```text
6
6
true
0
false
42
```
