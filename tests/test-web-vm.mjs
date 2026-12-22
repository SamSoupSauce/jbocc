// Unit & contract tests for JboVM (real Debian Slim + GNU Bash via v86).
import assert from "node:assert/strict";
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const JboVM = require("../docs/assets/jbo-vm.js");

function installMockCacheApi() {
  const store = new Map();
  let fetchCalls = 0;

  globalThis.caches = {
    async open() {
      return {
        async match(url) {
          if (!store.has(url)) return undefined;
          const { body, headers } = store.get(url);
          return new Response(body.slice(0), { status: 200, headers });
        },
        async put(url, res) {
          const body = await res.arrayBuffer();
          store.set(url, { body, headers: { "content-type": res.headers.get("content-type") || "application/octet-stream" } });
        },
      };
    },
  };

  globalThis.fetch = async (url) => {
    fetchCalls++;
    const payload = new Uint8Array([1, 2, 3, 4, 5]);
    return new Response(payload, {
      status: 200,
      headers: { "content-type": "application/octet-stream", "content-length": String(payload.byteLength) },
    });
  };

  return { getFetchCalls: () => fetchCalls };
}

function installMockIndexedDB() {
  const dbMap = new Map();

  function makeReq(executor) {
    const req = { result: undefined, error: null, onsuccess: null, onerror: null, onupgradeneeded: null };
    queueMicrotask(() => {
      try {
        executor(req);
      } catch (e) {
        req.error = e;
        if (req.onerror) req.onerror();
      }
    });
    return req;
  }

  globalThis.indexedDB = {
    open(name) {
      return makeReq((req) => {
        let stores = dbMap.get(name);
        const created = !stores;
        if (!stores) {
          stores = new Map();
          dbMap.set(name, stores);
        }
        const db = {
          objectStoreNames: { contains: (s) => stores.has(s) },
          createObjectStore: (s) => { stores.set(s, new Map()); },
          transaction(storeName) {
            const tx = {
              oncomplete: null,
              onerror: null,
              objectStore() {
                const map = stores.get(storeName);
                return {
                  get(key) {
                    return makeReq((r) => { r.result = map.get(key); if (r.onsuccess) r.onsuccess(); });
                  },
                  put(val, key) {
                    map.set(key, val);
                    queueMicrotask(() => { if (tx.oncomplete) tx.oncomplete(); });
                  },
                  delete(key) {
                    map.delete(key);
                    queueMicrotask(() => { if (tx.oncomplete) tx.oncomplete(); });
                  },
                };
              },
            };
            return tx;
          },
        };
        req.result = db;
        if (created && req.onupgradeneeded) req.onupgradeneeded();
        if (req.onsuccess) req.onsuccess();
      });
    },
  };
}

async function main() {
  // 1. Utility checks
  assert.equal(JboVM.stripAnsi("\x1b[32mdebian\x1b[0m:$ "), "debian:$ ");
  assert.equal(JboVM.formatBytes(1536), "1.5 KB");
  const b64 = JboVM.utf8ToBase64("cusku \"coi\".");
  assert.equal(Buffer.from(b64, "base64").toString("utf8"), "cusku \"coi\".");

  // 2. Config & v86 option builders for initrd, state, 9p, and cached restore
  const cfg = JboVM.resolveConfig({ baseUrl: "https://example.com/wiki/assets/vm/" });
  assert.equal(cfg.manifestUrl, "https://example.com/wiki/assets/vm/manifest.json");

  const bios = new ArrayBuffer(4);
  const vgaBios = new ArrayBuffer(4);
  const bzimage = new ArrayBuffer(8);
  const initrd = new ArrayBuffer(16);
  const saved = new ArrayBuffer(32);

  const initrdOpts = JboVM.buildV86Options(
    cfg,
    { mode: "initrd", cmdline: "console=ttyS0 rdinit=/init" },
    { wasmUrl: "/vm/v86.wasm", bios, vgaBios, bzimage, initrd },
    null
  );
  assert.equal(initrdOpts.bzimage.buffer, bzimage);
  assert.equal(initrdOpts.initrd.buffer, initrd);
  assert.equal(initrdOpts.cmdline, "console=ttyS0 rdinit=/init");
  assert.equal(initrdOpts.initial_state, undefined);

  const restoredOpts = JboVM.buildV86Options(
    cfg,
    { mode: "initrd", cmdline: "console=ttyS0 rdinit=/init" },
    { wasmUrl: "/vm/v86.wasm", bios, vgaBios, bzimage, initrd },
    saved
  );
  assert.equal(restoredOpts.initial_state.buffer, saved);
  assert.equal(restoredOpts.bzimage, undefined);

  const ninePOpts = JboVM.buildV86Options(
    cfg,
    { mode: "9p", filesystem: { basefs: "fs.json", baseurl: "base/" }, bzimage_initrd_from_filesystem: true },
    { wasmUrl: "/vm/v86.wasm", bios, vgaBios },
    null
  );
  assert.equal(ninePOpts.filesystem.basefs, "https://example.com/wiki/assets/vm/fs.json");
  assert.equal(ninePOpts.filesystem.baseurl, "https://example.com/wiki/assets/vm/base/");
  assert.equal(ninePOpts.bzimage_initrd_from_filesystem, true);

  // 3. Cache API hit on second load
  const mockCache = installMockCacheApi();
  const r1 = await JboVM.fetchCachedArrayBuffer("https://example.com/wiki/assets/vm/initrd.img");
  assert.equal(r1.cached, false);
  assert.equal(r1.buffer.byteLength, 5);
  assert.equal(mockCache.getFetchCalls(), 1);

  const r2 = await JboVM.fetchCachedArrayBuffer("https://example.com/wiki/assets/vm/initrd.img");
  assert.equal(r2.cached, true);
  assert.equal(r2.buffer.byteLength, 5);
  assert.equal(mockCache.getFetchCalls(), 1, "second load MUST come from Cache API");

  // 4. IndexedDB persistence across reloads
  installMockIndexedDB();
  const statePayload = new Uint8Array([9, 8, 7, 6]).buffer;
  await JboVM.idbSet("vm:page:v1", { buffer: statePayload, version: "v1" });
  const loaded = await JboVM.idbGet("vm:page:v1");
  assert.ok(loaded && loaded.buffer instanceof ArrayBuffer);
  assert.equal(loaded.buffer.byteLength, 4);
  await JboVM.idbDelete("vm:page:v1");
  assert.equal(await JboVM.idbGet("vm:page:v1"), null);

  console.log("ALL JBO-VM TESTS PASSED");
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
