# Wire Global IL Dropdown to Live WASM Playground

## Summary
Connect the header Input Language (`IL:`) dropdown in `docs/assets/jbo-highlight.js` directly to `docs/assets/jbo-playground.js` so switching IL (e.g., to `English (en)`) automatically passes `-il <code>` when running examples in `jbocc.wasm`.

## Requirements
- Track the currently selected IL code from `localStorage` (`jbocc_il_code`) and live dropdown change events.
- Pass `-il <code>` (when `code !== "jbo"`) to `jbo-worker.js` / `jbocc.wasm` on **Run** and inside the `jbocc` shell command.
- Keep the editable source synchronized cleanly without corrupting user edits when toggling IL.
- Display the active IL code in the playground toolbar badge (e.g., `env: page · il: en`).

## Verification & Acceptance Criteria
- [ ] Switching IL to `en` and clicking **Run** on an example executes through `jbocc.wasm` with `-il en`.
- [ ] Editing English code in the playground and clicking **Run** produces real `-il en` compiler diagnostics/output.
- [ ] Switching back to `jbo` runs without `-il en`.
- [ ] Existing `node tests/test-web-vfs.mjs` and browser checks pass.

---
<!-- Questions and clarifications log -->
