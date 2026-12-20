# NVIDIA CUDA PTX (`cuda-ptx`)

PTX 7.0 sm_50 kernel emitting global byte array via vprintf.

```sh
jbocc --emit examples/cuda-ptx/cuda-ptx.jbo
jbocc --target cuda-ptx -S examples/cuda-ptx/cuda-ptx.jbo -o cuda-ptx.S
```

See the [examples index](../README.md) and [language reference](../../docs/language.md).
