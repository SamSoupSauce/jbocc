# Teensy 4.1 (`teensy41`)

i.MX RT1062 @ 600 MHz pin 13 onboard LED blink.

```sh
jbocc --emit examples/teensy41/teensy41.jbo
jbocc --target teensy41 -S examples/teensy41/teensy41.jbo -o teensy41.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
