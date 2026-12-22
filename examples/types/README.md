# Arena-Backed Types & Resizing (`v0.6.0`)

Demonstrates the redesigned **v0.6.0** type system:

- **Only numbers** (`i8..i64`, `u8..u64`, `f32`, `f64`/`namcu`, plus `u8`-backed `jetnu`) are primitives.
- **Strings are the predefined struct `.lerfu`** backed by a compile-time arena pointer (`ptr`, `len`, `cap`).
- **Sized types** (`.lerfu` strings and `cnino liste` arrays) expose built-in resizing methods:
  - Incremental: `.grow(delta)` / `.jmina(delta)`
  - Bulk length: `.resize(new_len)` / `.zmadu(new_len)`
  - Bulk capacity: `.reserve(new_cap)`
  - Inspection: `.len()`, `.cap()`, `.ptr()`, and `.at(idx)` (on `.lerfu`)
- **First-class structs** work as nested fields (`ckaji .pos klesi du .pos.`, `ckaji .name klesi du .lerfu.`), array elements (`cnino liste swarm vasru 3 .entity`), and function return types.

## Run

```sh
jbocc --run types.jbo
```
