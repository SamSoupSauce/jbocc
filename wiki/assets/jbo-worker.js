/*
 * Disposable Web Worker sandbox for JB-OCC-WEB-003.
 *
 * The authoritative shared VFS lives in the main-thread coordinator (jbo-vfs.js),
 * NOT inside this worker. Each run receives a snapshot and posts back a diff on
 * completion so worker.terminate() on timeout/Stop never destroys earlier files.
 */
"use strict";

const DEFAULT_MAX_OUTPUT = 64 * 1024;
let emFactoryLoaded = false;

function readEmFs(FS, root) {
  const out = {};
  function walk(dir) {
    let entries = [];
    try { entries = FS.readdir(dir); } catch (_) { return; }
    for (const name of entries) {
      if (name === "." || name === "..") continue;
      const full = dir === "/" ? "/" + name : dir + "/" + name;
      try {
        const st = FS.stat(full);
        if (FS.isDir(st.mode)) walk(full);
        else out[full] = FS.readFile(full, { encoding: "utf8" });
      } catch (_) {}
    }
  }
  walk(root);
  return out;
}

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
    // Run emitted WebAssembly module directly via WebAssembly.instantiate
    if (msg.mode === "run-wasm" && msg.wasmBytes) {
      const memPages = Math.max(1, Math.min(256, Math.ceil(maxMemory / 65536)));
      const mod = await WebAssembly.compile(msg.wasmBytes);
      let inst = null;
      const imports = {
        env: {
          memory: new WebAssembly.Memory({ initial: 1, maximum: memPages }),
          print_line: (ptr, len) => {
            const bytes = new Uint8Array(inst.exports.memory.buffer, ptr, len);
            pushOut("out", new TextDecoder().decode(bytes) + "\n");
          },
        },
      };
      inst = await WebAssembly.instantiate(mod, imports);
      if (inst.exports && typeof inst.exports.main === "function") inst.exports.main();
      self.postMessage({ id, stdout, stderr, exitCode: 0, vfsDiff: { writes, deletes }, truncated });
      return;
    }

    // Load Emscripten-built jbocc.js + jbocc.wasm lazily
    const jsUrl = (wasmUrl || "").replace(/\.wasm(?:\?.*)?$/, ".js");
    if (!emFactoryLoaded && jsUrl) {
      try {
        importScripts(jsUrl);
        emFactoryLoaded = typeof self.createJbocc === "function";
      } catch (_) {
        emFactoryLoaded = false;
      }
    }

    if (!emFactoryLoaded || typeof self.createJbocc !== "function") {
      const hint = jsUrl ? `(${jsUrl} not found)` : "(no wasmUrl configured)";
      pushOut(
        "err",
        `jbocc WASM compiler asset is unavailable ${hint}.\n` +
          "Run `bash scripts/build_wasm.sh` (with Emscripten) or let GitHub Actions build wiki/assets/jbocc.wasm.\n"
      );
      self.postMessage({ id, stdout, stderr, exitCode: 127, vfsDiff: { writes, deletes }, truncated });
      return;
    }

    const mod = await self.createJbocc({
      print: (line) => pushOut("out", line + "\n"),
      printErr: (line) => pushOut("err", line + "\n"),
      locateFile: (p) => (p.endsWith(".wasm") && wasmUrl ? wasmUrl : p),
    });

    // Populate Emscripten's disposable in-memory FS from the coordinator snapshot
    const FS = mod.FS;
    const workRoot = "/work";
    try { FS.mkdir(workRoot); } catch (_) {}
    const before = {};
    if (vfsSnapshot && vfsSnapshot.files) {
      for (const [k, v] of Object.entries(vfsSnapshot.files)) {
        const dst = workRoot + (k.startsWith("/") ? k : "/" + k);
        const parts = dst.split("/").filter(Boolean);
        let cur = "";
        for (let i = 0; i < parts.length - 1; i++) {
          cur += "/" + parts[i];
          try { FS.mkdir(cur); } catch (_) {}
        }
        FS.writeFile(dst, v);
        before[dst] = v;
      }
    }
    const ilArgs = [];
    if (msg.ilCode && msg.ilCode !== "jbo") {
      if (msg.ilCode === "en") {
        ilArgs.push("-il", "en");
      } else if (msg.ilJson) {
        const ilPath = workRoot + "/.jbocc-il.json";
        FS.writeFile(ilPath, JSON.stringify(msg.ilJson));
        ilArgs.push("-il", ilPath);
      }
    }
    const baseArgs = Array.isArray(args) && args.length ? args.slice() : ["--run", "--eval", String(source || "")];
    if (!baseArgs.includes("--run") && !baseArgs.includes("--eval") && !baseArgs.includes("--emit") && !baseArgs.includes("--wasm")) {
      baseArgs.unshift("--run", "--eval", String(source || ""));
    }
    const runArgs = ilArgs.concat(baseArgs);
    FS.chdir(workRoot);
    let exitCode = 0;
    try {
      exitCode = mod.callMain(runArgs) || 0;
    } catch (e) {
      exitCode = typeof e.status === "number" ? e.status : 1;
    }

    // Compute diff back into coordinator VFS coordinates (strip /work prefix)
    const after = readEmFs(FS, workRoot);
    for (const [k, v] of Object.entries(after)) {
      if (before[k] !== v) writes[k.slice(workRoot.length) || "/"] = v;
    }
    for (const k of Object.keys(before)) {
      if (!(k in after)) deletes.push(k.slice(workRoot.length) || "/");
    }

    self.postMessage({ id, stdout, stderr, exitCode, vfsDiff: { writes, deletes }, truncated });
  } catch (err) {
    pushOut("err", `${err && err.message ? err.message : String(err)}\n`);
    self.postMessage({ id, stdout, stderr, exitCode: 1, vfsDiff: { writes, deletes }, truncated });
  }
};
