# English Input Language (`-il en`)

Demonstrates selecting an alternate input token language with `-il` / `--input-language` using the formal JSON Schema ([schema/language.schema.json](../../schema/language.schema.json)) and built-in/external English token table ([lang/en.json](../../lang/en.json)).

## Run

```sh
jbocc --run -il en english.jbo
jbocc --run --input-language en english.jbo
jbocc --run -il ../../lang/en.json english.jbo
```

Expected output:

```text
Hello, world!
```
