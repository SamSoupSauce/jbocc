/*
 * Disposable Web Worker sandbox for JB-OCC-WEB-003.
 *
 * The authoritative shared VFS lives in the main-thread coordinator (jbo-vfs.js),
 * NOT inside this worker. Each run receives a snapshot and posts back a diff on
 * completion so worker.terminate() on timeout/Stop never destroys earlier files.
 */
"use strict";

const DEFAULT_MAX_OUTPUT = 64 * 1024;
let cachedWasmModule = null;

self.onmessage = async function (ev) {
  const msg = ev.data || {};
  const { id, wasmUrl, source, args, vfsSnapshot, limits } = msg;
  const maxOutput = (limits && limits.maxOutputBytes) || DEFAULT_MAX_OUTPUT;
  const maxMemory = (limits && limits.maxMemoryBytes) || 16 * 1024 * 1024;

  let stdout = "";
  let stderr = "";
  const writes = {};
  const deletes = [];
  let truncated = false;

  function pushOut(kind, chunk) {
    if (truncated) return;
    const text = String(chunk);
    if (stdout.length + stderr.length + text.length > maxOutput) {
      truncated = true;
      return;
    }
    if (kind === "out") stdout += text;
    else stderr += text;
  }

  try {
    // Support running pre-compiled WASM modules emitted by `jbocc --wasm`
    if (msg.mode === "run-wasm" && msg.wasmBytes) {
      const memPages = Math.max(1, Math.min(256, Math.ceil(maxMemory / 65536)));
      const mod = await WebAssembly.compile(msg.wasmBytes);
      const imports = {
        env: {
          memory: new WebAssembly.Memory({ initial: 1, maximum: memPages }),
          print_line: (ptr, len) => {
            const bytes = new Uint8Array(inst.exports.memory.buffer, ptr, len);
            pushOut("out", new TextDecoder().decode(bytes) + "\n");
          },
        },
      };
      const inst = await WebAssembly.instantiate(mod, imports);
      if (inst.exports && typeof inst.exports.main === "function") {
        inst.exports.main();
      }
      self.postMessage({ id, stdout, stderr, exitCode: 0, vfsDiff: { writes, deletes }, truncated });
      return;
    }

    // Attempt lazy load of versioned jbocc.wasm compiler asset when configured
    if (wasmUrl && !cachedWasmModule) {
      const resp = await fetch(wasmUrl);
      if (resp.ok) {
        const bytes = await resp.arrayBuffer();
        cachedWasmModule = await WebAssembly.compile(bytes);
      }
    }

    if (!cachedWasmModule) {
      const hint = wasmUrl ? `(${wasmUrl} not found)` : "(no wasmUrl configured)";
      pushOut(
        "err",
        `jbocc WASM compiler asset is unavailable ${hint}.\n` +
          "Build jbocc.wasm with Emscripten/WASI and publish it alongside the site assets.\n"
      );
      self.postMessage({
        id,
        stdout,
        stderr,
        exitCode: 127,
        vfsDiff: { writes, deletes },
        truncated,
      });
      return;
    }

    void source;
    void args;
    void vfsSnapshot;
    self.postMessage({
      id,
      stdout,
      stderr: "jbocc.wasm loaded; Emscripten/WASI entry invocation pending published build.\n",
      exitCode: 1,
      vfsDiff: { writes, deletes },
      truncated,
    });
  } catch (err) {
    pushOut("err", `${err && err.message ? err.message : String(err)}\n`);
    self.postMessage({ id, stdout, stderr, exitCode: 1, vfsDiff: { writes, deletes }, truncated });
  }
};
