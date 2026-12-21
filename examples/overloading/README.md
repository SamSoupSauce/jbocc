# Fixed-Width Types & Operator Overloading (`pamei`)

`jbocc` includes a formal static type system with fixed bit-sized numeric types (`i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`, `u64`, `f32`, `f64`, plus `jetnu`, `lerfu`, `noda`) and operator overloading for **all binary and unary operators across all types**:

```text
i32 a = 3.
i32 b = 4.

pamei (x: i32) + (y: i32) i32 gasnu
    xruti x * 10 + y.
fanmo pamei.

pamei -(v: i32) i32 gasnu
    xruti 0 - v * 2.
fanmo pamei.

a + b.   # 34
-a.      # -6
```

```sh
jbocc --run examples/overloading/overloading.jbo
# -128
# 255
# 1.5
# 34
# -6
```

See the [examples index](../README.md) and [language reference](../../docs/language.md#fixed-width-types-and-operator-overloading).
