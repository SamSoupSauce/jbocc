/*
 * Real Alpine Linux (x86) + full GNU Bash virtual machine manager
 * powered by v86 (x86-to-WebAssembly emulator) for jbocc documentation.
 *
 * Features:
 *   - No COOP/COEP or SharedArrayBuffer required (works on GitHub Pages).
 *   - Two-layer caching between page loads:
 *       1. Cache API (`jbocc-alpine-vm-assets-v1`) for kernel/initrd/state/BIOS/WASM.
 *       2. IndexedDB (`jbocc-debian-vm-db`) for live VM RAM state (`save_state` / `restore_state`).
 *   - Auto-configures from `<baseUrl>manifest.json` supporting `state`, `9p`, and `initrd` modes.
 *   - Attaches xterm.js serial console when available, with automatic built-in ANSI/line fallback.
 *   - Syncs playground `.jbo` code into `/workspace/` inside the guest OS.
 */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.JboVM = factory();
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  const DEFAULT_CACHE_NAME = "jbocc-alpine-vm-assets-v2";
  const DEFAULT_DB_NAME = "jbocc-debian-vm-db";
  const DEFAULT_DB_STORE = "states";
  const DEFAULT_MEMORY_SIZE = 512 * 1024 * 1024;
  const DEFAULT_VGA_MEMORY_SIZE = 8 * 1024 * 1024;
  const XTERM_JS_URL = "https://cdn.jsdelivr.net/npm/@xterm/xterm@5.5.0/lib/xterm.js";
  const XTERM_CSS_URL = "https://cdn.jsdelivr.net/npm/@xterm/xterm@5.5.0/css/xterm.css";

  function getScriptBaseUrl() {
    if (typeof document === "undefined") return "/assets/vm/";
    const scriptEl =
      document.currentScript ||
      Array.from(document.scripts || []).find((s) => (s.src || "").includes("jbo-vm.js"));
    if (scriptEl && scriptEl.src) {
      return scriptEl.src.replace(/jbo-vm\.js(?:\?.*)?$/, "vm/");
    }
    return "/assets/vm/";
  }

  function joinUrl(base, rel) {
    if (!rel) return "";
    if (/^https?:\/\//i.test(rel) || rel.startsWith("/")) return rel;
    return (base.endsWith("/") ? base : base + "/") + rel.replace(/^\.\//, "");
  }

  function formatBytes(bytes) {
    if (!Number.isFinite(bytes) || bytes <= 0) return "0 B";
    const units = ["B", "KB", "MB", "GB"];
    let idx = 0;
    let val = bytes;
    while (val >= 1024 && idx < units.length - 1) {
      val /= 1024;
      idx++;
    }
    return `${val.toFixed(idx === 0 ? 0 : 1)} ${units[idx]}`;
  }

  function stripAnsi(text) {
    return String(text || "").replace(/\x1b\[[0-9;?]*[A-Za-z]/g, "").replace(/\x1b\][^\x07]*\x07/g, "");
  }

  function utf8ToBase64(str) {
    const bytes = new TextEncoder().encode(String(str || ""));
    let bin = "";
    for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
    if (typeof btoa === "function") return btoa(bin);
    return Buffer.from(bytes).toString("base64");
  }

  /* ---------- IndexedDB live state persistence ---------- */

  function openStateDb(dbName, storeName) {
    return new Promise((resolve, reject) => {
      if (typeof indexedDB === "undefined") {
        resolve(null);
        return;
      }
      const req = indexedDB.open(dbName || DEFAULT_DB_NAME, 1);
      req.onupgradeneeded = () => {
        const db = req.result;
        if (!db.objectStoreNames.contains(storeName || DEFAULT_DB_STORE)) {
          db.createObjectStore(storeName || DEFAULT_DB_STORE);
        }
      };
      req.onsuccess = () => resolve(req.result);
      req.onerror = () => reject(req.error || new Error("Failed to open IndexedDB"));
    });
  }

  async function idbGet(key, opts) {
    const dbName = (opts && opts.dbName) || DEFAULT_DB_NAME;
    const storeName = (opts && opts.storeName) || DEFAULT_DB_STORE;
    const db = await openStateDb(dbName, storeName);
    if (!db) return null;
    return new Promise((resolve, reject) => {
      const tx = db.transaction(storeName, "readonly");
      const req = tx.objectStore(storeName).get(key);
      req.onsuccess = () => resolve(req.result || null);
      req.onerror = () => reject(req.error || new Error("IndexedDB read failed"));
    });
  }

  async function idbSet(key, value, opts) {
    const dbName = (opts && opts.dbName) || DEFAULT_DB_NAME;
    const storeName = (opts && opts.storeName) || DEFAULT_DB_STORE;
    const db = await openStateDb(dbName, storeName);
    if (!db) return false;
    return new Promise((resolve, reject) => {
      const tx = db.transaction(storeName, "readwrite");
      tx.objectStore(storeName).put(value, key);
      tx.oncomplete = () => resolve(true);
      tx.onerror = () => reject(tx.error || new Error("IndexedDB write failed"));
    });
  }

  async function idbDelete(key, opts) {
    const dbName = (opts && opts.dbName) || DEFAULT_DB_NAME;
    const storeName = (opts && opts.storeName) || DEFAULT_DB_STORE;
    const db = await openStateDb(dbName, storeName);
    if (!db) return false;
    return new Promise((resolve, reject) => {
      const tx = db.transaction(storeName, "readwrite");
      tx.objectStore(storeName).delete(key);
      tx.oncomplete = () => resolve(true);
      tx.onerror = () => reject(tx.error || new Error("IndexedDB delete failed"));
    });
  }

  /* ---------- Cache API asset fetcher ---------- */

  async function fetchCachedArrayBuffer(url, opts) {
    const o = opts || {};
    const cacheName = o.cacheName || DEFAULT_CACHE_NAME;
    const onProgress = typeof o.onProgress === "function" ? o.onProgress : null;
    let cache = null;

    if (typeof caches !== "undefined" && caches && typeof caches.open === "function") {
      try {
        cache = await caches.open(cacheName);
        const hit = await cache.match(url);
        if (hit && hit.ok) {
          const buf = await hit.arrayBuffer();
          if (onProgress) onProgress({ url, loaded: buf.byteLength, total: buf.byteLength, cached: true });
          return { buffer: buf, cached: true };
        }
      } catch (_) {
        cache = null;
      }
    }

    const res = await fetch(url);
    if (!res.ok) {
      throw new Error(`HTTP ${res.status} loading ${url}`);
    }

    const total = Number(res.headers.get("content-length")) || 0;
    let buf;
    if (res.body && typeof res.body.getReader === "function" && onProgress) {
      const reader = res.body.getReader();
      const chunks = [];
      let loaded = 0;
      while (true) {
        const { value, done } = await reader.read();
        if (done) break;
        if (value) {
          chunks.push(value);
          loaded += value.byteLength;
          onProgress({ url, loaded, total, cached: false });
        }
      }
      const merged = new Uint8Array(loaded);
      let off = 0;
      for (const c of chunks) {
        merged.set(c, off);
        off += c.byteLength;
      }
      buf = merged.buffer;
    } else {
      buf = await res.arrayBuffer();
      if (onProgress) onProgress({ url, loaded: buf.byteLength, total: total || buf.byteLength, cached: false });
    }

    if (cache) {
      try {
        await cache.put(
          url,
          new Response(buf.slice(0), {
            status: 200,
            headers: {
              "content-type": res.headers.get("content-type") || "application/octet-stream",
              "content-length": String(buf.byteLength),
            },
          })
        );
      } catch (_) {
        // Ignore quota / opaque cache errors; asset is still usable in memory.
      }
    }

    return { buffer: buf, cached: false };
  }

  /* ---------- Script / stylesheet loader ---------- */

  const loadedScripts = new Map();

  function loadScriptOnce(url) {
    if (loadedScripts.has(url)) return loadedScripts.get(url);
    const p = new Promise((resolve, reject) => {
      if (typeof document === "undefined") {
        reject(new Error("DOM unavailable"));
        return;
      }
      const s = document.createElement("script");
      s.src = url;
      s.async = true;
      s.onload = () => resolve(true);
      s.onerror = () => {
        loadedScripts.delete(url);
        reject(new Error(`Failed to load script: ${url}`));
      };
      document.head.appendChild(s);
    });
    loadedScripts.set(url, p);
    return p;
  }

  function loadCssOnce(url) {
    if (typeof document === "undefined") return;
    if (document.querySelector(`link[data-jbo-vm-css="${url}"]`)) return;
    const link = document.createElement("link");
    link.rel = "stylesheet";
    link.href = url;
    link.dataset.jboVmCss = url;
    document.head.appendChild(link);
  }

  /* ---------- Manifest resolution ---------- */

  function resolveConfig(overrides) {
    const globalCfg = (typeof window !== "undefined" && window.JBO_VM_CONFIG) || {};
    const cfg = Object.assign({}, globalCfg, overrides || {});
    const baseUrl = cfg.baseUrl || getScriptBaseUrl();
    return {
      baseUrl: baseUrl.endsWith("/") ? baseUrl : baseUrl + "/",
      cacheName: cfg.cacheName || DEFAULT_CACHE_NAME,
      dbName: cfg.dbName || DEFAULT_DB_NAME,
      storeName: cfg.storeName || DEFAULT_DB_STORE,
      memorySize: cfg.memorySize || DEFAULT_MEMORY_SIZE,
      vgaMemorySize: cfg.vgaMemorySize || DEFAULT_VGA_MEMORY_SIZE,
      vmVersion: cfg.vmVersion || "alpine-v3.21-v2",
      mode: cfg.mode || "auto",
      xtermJsUrl: cfg.xtermJsUrl || XTERM_JS_URL,
      xtermCssUrl: cfg.xtermCssUrl || XTERM_CSS_URL,
      manifestUrl: cfg.manifestUrl || joinUrl(baseUrl, "manifest.json"),
    };
  }

  async function loadManifest(cfg) {
    const res = await fetch(cfg.manifestUrl, { cache: "no-cache" });
    if (!res.ok) {
      throw new Error(
        `Alpine Linux VM manifest not found (${cfg.manifestUrl}, HTTP ${res.status}). ` +
          `Build the image with \`bash scripts/build_alpine_vm.sh\` or let GitHub Actions build wiki/assets/vm/.`
      );
    }
    const manifest = await res.json();
    if (!manifest || typeof manifest !== "object") {
      throw new Error("Invalid Alpine Linux VM manifest.json");
    }
    return manifest;
  }

  function buildV86Options(cfg, manifest, assets, savedStateBuffer) {
    const mode = cfg.mode !== "auto" ? cfg.mode : (manifest.mode || "initrd");
    const opts = {
      wasm_path: assets.wasmUrl,
      memory_size: manifest.memory_size || cfg.memorySize,
      vga_memory_size: manifest.vga_memory_size || cfg.vgaMemorySize,
      bios: { buffer: assets.bios },
      vga_bios: { buffer: assets.vgaBios },
      autostart: false,
      disable_speaker: true,
      disable_mouse: true,
      disable_keyboard: true,
    };

    if (mode === "9p" && manifest.filesystem) {
      opts.filesystem = {
        basefs: joinUrl(cfg.baseUrl, manifest.filesystem.basefs),
        baseurl: joinUrl(cfg.baseUrl, manifest.filesystem.baseurl),
      };
      if (manifest.bzimage_initrd_from_filesystem) {
        opts.bzimage_initrd_from_filesystem = true;
      }
    }

    if (savedStateBuffer) {
      opts.initial_state = { buffer: savedStateBuffer };
    } else if (mode === "state" && assets.initialState) {
      opts.initial_state = { buffer: assets.initialState };
    } else {
      if (assets.bzimage) opts.bzimage = { buffer: assets.bzimage };
      if (assets.initrd) opts.initrd = { buffer: assets.initrd };
      if (manifest.cmdline) opts.cmdline = manifest.cmdline;
    }

    return opts;
  }

  /* ---------- Per-env VM session manager ---------- */

  const sessions = new Map();

  function createSession(envName, overrides) {
    const cfg = resolveConfig(overrides);
    const key = envName || "page";
    const listeners = new Set();

    let emulator = null;
    let state = "idle"; // idle | loading | booting | ready | error
    let statusText = "Alpine Linux (GNU Bash) not started";
    let cacheLabel = "";
    let progress = 0; // 0..100
    let manifest = null;
    let has9p = false;
    let term = null;
    let fallbackPre = null;
    let fallbackBuf = "";
    let bootPromise = null;
    let autoSaveBound = false;
    let lastError = null;
    let serialOutputListeners = new Set();
    let rawSerialHistory = "";
    let bashReady = false;
    let bashWaitTail = "";
    const MAX_SERIAL_HISTORY = 64 * 1024;

    function stateKey() {
      const ver = (manifest && manifest.version) || cfg.vmVersion;
      return `vm:${key}:${ver}`;
    }

    function emit() {
      const snap = { state, statusText, cacheLabel, progress, has9p, lastError, manifest };
      listeners.forEach((cb) => {
        try { cb(snap); } catch (_) {}
      });
    }

    function setStatus(nextState, text, extra) {
      state = nextState;
      statusText = text;
      if (extra && extra.cacheLabel !== undefined) cacheLabel = extra.cacheLabel;
      if (extra && extra.progress !== undefined) progress = extra.progress;
      if (extra && extra.lastError !== undefined) lastError = extra.lastError;
      emit();
    }

    function markBashReadyIfPrompt(ch) {
      if (bashReady || state !== "booting") return;
      bashWaitTail += ch;
      if (bashWaitTail.length > 512) bashWaitTail = bashWaitTail.slice(-256);
      const plain = stripAnsi(bashWaitTail);
      if (/(?:jbocc-alpine:|jbocc-debian:)[^\n]*#\s*$/.test(plain) || /\/workspace[^\n]*#\s*$/.test(plain)) {
        bashReady = true;
        setStatus("ready", "Alpine Linux ready (GNU Bash)", { progress: 100 });
      }
    }

    function handleSerialByte(byte) {
      const ch = String.fromCharCode(byte);
      rawSerialHistory += ch;
      if (rawSerialHistory.length > MAX_SERIAL_HISTORY) {
        rawSerialHistory = rawSerialHistory.slice(-Math.floor(MAX_SERIAL_HISTORY * 0.75));
      }
      if (term) {
        term.write(ch);
      } else if (fallbackPre) {
        fallbackBuf += ch;
        if (fallbackBuf.length > 64 * 1024) fallbackBuf = fallbackBuf.slice(-48 * 1024);
        fallbackPre.textContent = stripAnsi(fallbackBuf);
        fallbackPre.scrollTop = fallbackPre.scrollHeight;
      }
      markBashReadyIfPrompt(ch);
      serialOutputListeners.forEach((cb) => {
        try { cb(byte, ch); } catch (_) {}
      });
    }

    function rewriteScreenForIL(langCode, langData) {
      if (!rawSerialHistory) return;
      const remap = (window.JboIL && typeof window.JboIL.remapSource === "function")
        ? window.JboIL.remapSource
        : (s) => s;
      const rewritten = (langCode && langCode !== "jbo" && langData)
        ? remap(rawSerialHistory, langData)
        : rawSerialHistory;
      if (term) {
        term.reset();
        term.write(rewritten);
      } else if (fallbackPre) {
        fallbackPre.textContent = stripAnsi(rewritten);
        fallbackPre.scrollTop = fallbackPre.scrollHeight;
      }
    }

    function sendSerial(data) {
      if (!emulator || state !== "ready") return false;
      emulator.serial0_send(String(data));
      return true;
    }

    async function ensureTerminal(containerEl) {
      if (!containerEl) return null;
      containerEl.innerHTML = "";
      fallbackPre = null;

      try {
        loadCssOnce(cfg.xtermCssUrl);
        if (typeof window.Terminal !== "function") {
          await loadScriptOnce(cfg.xtermJsUrl);
        }
        if (typeof window.Terminal === "function") {
          const t = new window.Terminal({
            cursorBlink: true,
            convertEol: false,
            fontSize: 13,
            fontFamily: "ui-monospace, SFMono-Regular, Menlo, monospace",
            theme: {
              background: "#020617",
              foreground: "#e2e8f0",
              cursor: "#60a5fa",
              selectionBackground: "rgba(96, 165, 250, 0.35)",
            },
            rows: 16,
            cols: 80,
          });
          t.open(containerEl);
          t.onData((data) => {
            if (emulator) emulator.serial0_send(data);
          });
          term = t;
          return t;
        }
      } catch (_) {
        // Fall through to built-in serial fallback below.
      }

      // Built-in fallback console if xterm.js cannot be loaded (e.g. offline).
      const pre = document.createElement("pre");
      pre.className = "jbo-vm-fallback-out";
      const inputRow = document.createElement("div");
      inputRow.className = "jbo-vm-fallback-row";
      const input = document.createElement("input");
      input.type = "text";
      input.className = "jbo-vm-fallback-input";
      input.placeholder = "Type a GNU Bash command and press Enter...";
      input.setAttribute("aria-label", "Alpine GNU Bash command input");
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "jbo-vm-fallback-send";
      btn.textContent = "Send";
      function submit() {
        const line = input.value;
        input.value = "";
        if (emulator) emulator.serial0_send(line + "\n");
      }
      btn.addEventListener("click", submit);
      input.addEventListener("keydown", (e) => {
        if (e.key === "Enter") submit();
        else if (e.ctrlKey && e.key.toLowerCase() === "c") {
          e.preventDefault();
          if (emulator) emulator.serial0_send("\x03");
        }
      });
      inputRow.appendChild(input);
      inputRow.appendChild(btn);
      containerEl.appendChild(pre);
      containerEl.appendChild(inputRow);
      fallbackPre = pre;
      return null;
    }

    function bindAutoSave() {
      if (autoSaveBound || typeof window === "undefined") return;
      autoSaveBound = true;
      const saveQuiet = () => {
        if (state === "ready" && emulator) {
          saveState().catch(() => {});
        }
      };
      window.addEventListener("pagehide", saveQuiet);
      document.addEventListener("visibilitychange", () => {
        if (document.visibilityState === "hidden") saveQuiet();
      });
    }

    async function boot(containerEl, opts) {
      if (containerEl && !term && !fallbackPre) {
        await ensureTerminal(containerEl);
      }
      if (state === "ready" && emulator) return emulator;
      if (bootPromise) return bootPromise;

      const forceFresh = Boolean(opts && opts.forceFresh);
      bootPromise = (async () => {
        try {
          setStatus("loading", "Loading Alpine Linux VM manifest…", { progress: 5, lastError: null });
          manifest = await loadManifest(cfg);

          const libUrl = joinUrl(cfg.baseUrl, manifest.libv86 || "libv86.js");
          const wasmUrl = joinUrl(cfg.baseUrl, manifest.wasm || "v86.wasm");
          const biosUrl = joinUrl(cfg.baseUrl, manifest.bios || "seabios.bin");
          const vgaBiosUrl = joinUrl(cfg.baseUrl, manifest.vga_bios || "vgabios.bin");

          if (typeof window.V86 !== "function") {
            setStatus("loading", "Loading v86 emulator runtime…", { progress: 12 });
            await loadScriptOnce(libUrl);
          }
          if (typeof window.V86 !== "function") {
            throw new Error("v86 runtime failed to expose window.V86");
          }

          let savedState = null;
          if (!forceFresh) {
            try {
              const rec = await idbGet(stateKey(), cfg);
              if (rec && rec.buffer instanceof ArrayBuffer) {
                savedState = rec.buffer;
                setStatus("loading", "Found cached VM snapshot in IndexedDB…", {
                  cacheLabel: "IDB Snapshot",
                  progress: 25,
                });
              }
            } catch (_) {
              savedState = null;
            }
          }

          const assetProgress = (label, basePct, spanPct) => (info) => {
            const frac = info.total > 0 ? Math.min(1, info.loaded / info.total) : 0.5;
            const pct = Math.round(basePct + frac * spanPct);
            const tag = info.cached ? "cached" : `${formatBytes(info.loaded)}${info.total ? " / " + formatBytes(info.total) : ""}`;
            setStatus("loading", `${label} (${tag})`, { progress: pct });
          };

          const biosRes = await fetchCachedArrayBuffer(biosUrl, {
            cacheName: cfg.cacheName,
            onProgress: assetProgress("Loading SeaBIOS", 25, 10),
          });
          const vgaRes = await fetchCachedArrayBuffer(vgaBiosUrl, {
            cacheName: cfg.cacheName,
            onProgress: assetProgress("Loading VGA BIOS", 35, 10),
          });

          const assets = {
            wasmUrl,
            bios: biosRes.buffer,
            vgaBios: vgaRes.buffer,
            bzimage: null,
            initrd: null,
            initialState: null,
          };

          let allCached = biosRes.cached && vgaRes.cached;

          if (!savedState) {
            const mode = cfg.mode !== "auto" ? cfg.mode : (manifest.mode || "initrd");
            if (mode === "state" && manifest.initial_state) {
              const stRes = await fetchCachedArrayBuffer(joinUrl(cfg.baseUrl, manifest.initial_state), {
                cacheName: cfg.cacheName,
                onProgress: assetProgress("Loading Alpine Linux state image", 45, 45),
              });
              assets.initialState = stRes.buffer;
              allCached = allCached && stRes.cached;
            } else {
              if (manifest.bzimage) {
                const kRes = await fetchCachedArrayBuffer(joinUrl(cfg.baseUrl, manifest.bzimage), {
                  cacheName: cfg.cacheName,
                  onProgress: assetProgress("Loading Linux kernel", 45, 20),
                });
                assets.bzimage = kRes.buffer;
                allCached = allCached && kRes.cached;
              }
              if (manifest.initrd) {
                const iRes = await fetchCachedArrayBuffer(joinUrl(cfg.baseUrl, manifest.initrd), {
                  cacheName: cfg.cacheName,
                  onProgress: assetProgress("Loading Alpine Linux rootfs", 65, 25),
                });
                assets.initrd = iRes.buffer;
                allCached = allCached && iRes.cached;
              }
            }
          }

          if (!cacheLabel) {
            cacheLabel = savedState ? "IDB Snapshot" : allCached ? "Asset Cache" : "Downloaded";
          }

          setStatus("booting", savedState ? "Restoring Alpine Linux snapshot…" : "Booting Alpine Linux (GNU Bash)…", {
            progress: 92,
            cacheLabel,
          });

          if (emulator) {
            try { await emulator.destroy(); } catch (_) {}
            emulator = null;
          }

          const v86Opts = buildV86Options(cfg, manifest, assets, savedState);
          has9p = Boolean(v86Opts.filesystem);
          emulator = new window.V86(v86Opts);
          emulator.add_listener("serial0-output-byte", handleSerialByte);
          emulator.add_listener("9p-attach", () => {
            has9p = true;
            emit();
          });

          await new Promise((resolve, reject) => {
            let done = false;
            emulator.add_listener("emulator-ready", () => {
              if (done) return;
              done = true;
              resolve();
            });
            emulator.add_listener("download-error", (err) => {
              if (done) return;
              done = true;
              reject(new Error(`v86 download error: ${(err && err.file_name) || "unknown"}`));
            });
          });

          bashReady = false;
          bashWaitTail = "";
          await emulator.run();
          bindAutoSave();
          setStatus(
            "booting",
            savedState
              ? "Restoring snapshot… waiting for GNU Bash"
              : "Booting Alpine Linux… waiting for GNU Bash",
            { progress: 96 }
          );
          // For restored snapshots, nudge the running shell so it re-emits its prompt.
          if (savedState) {
            setTimeout(() => {
              if (!bashReady && emulator && state === "booting") {
                try { emulator.serial0_send("\n"); } catch (_) {}
              }
            }, 350);
          }
          return emulator;
        } catch (err) {
          const msg = err && err.message ? err.message : String(err);
          setStatus("error", msg, { lastError: msg, progress: 0 });
          if (term) {
            term.writeln(`\r\n\x1b[31m[jbocc-vm] ${msg}\x1b[0m\r\n`);
          } else if (fallbackPre) {
            fallbackBuf += `\n[jbocc-vm] ${msg}\n`;
            fallbackPre.textContent = stripAnsi(fallbackBuf);
          }
          throw err;
        } finally {
          bootPromise = null;
        }
      })();

      return bootPromise;
    }

    async function saveState() {
      if (!emulator || state !== "ready") {
        throw new Error("VM is not running");
      }
      setStatus("ready", "Saving Alpine Linux snapshot to IndexedDB…");
      const buffer = await emulator.save_state();
      await idbSet(
        stateKey(),
        { buffer, savedAt: Date.now(), version: (manifest && manifest.version) || cfg.vmVersion },
        cfg
      );
      setStatus("ready", `Snapshot cached (${formatBytes(buffer.byteLength)})`, {
        cacheLabel: "IDB Snapshot",
      });
      return buffer.byteLength;
    }

    async function resetVm(containerEl) {
      if (manifest) {
        await idbDelete(stateKey(), cfg).catch(() => {});
      } else {
        await idbDelete(`vm:${key}:${cfg.vmVersion}`, cfg).catch(() => {});
      }
      if (emulator) {
        try { await emulator.destroy(); } catch (_) {}
        emulator = null;
      }
      fallbackBuf = "";
      rawSerialHistory = "";
      bashReady = false;
      bashWaitTail = "";
      if (term) term.clear();
      if (fallbackPre) fallbackPre.textContent = "";
      setStatus("idle", "Cleared cached snapshot; rebooting fresh…", { cacheLabel: "Fresh", progress: 0 });
      return boot(containerEl, { forceFresh: true });
    }

    async function syncFile(filePath, content) {
      if (!emulator || state !== "ready") {
        throw new Error("Boot Alpine Linux first to sync files into /workspace.");
      }
      const cleanPath = String(filePath || "/workspace/main.jbo").startsWith("/")
        ? String(filePath || "/workspace/main.jbo")
        : `/workspace/${filePath}`;
      const bytes = new TextEncoder().encode(String(content || ""));

      if (has9p && typeof emulator.create_file === "function") {
        try {
          await emulator.create_file(cleanPath, bytes);
          setStatus("ready", `Synced ${cleanPath} (${bytes.byteLength} B)`);
          return { method: "9p", path: cleanPath };
        } catch (_) {
          // Fall back to base64 serial write if 9p mount isn't writable at that path.
        }
      }

      const b64 = utf8ToBase64(content);
      const dir = cleanPath.replace(/\/[^/]+$/, "") || "/";
      const cmd = `mkdir -p '${dir.replace(/'/g, "'\\''")}' && printf '%s' '${b64}' | base64 -d > '${cleanPath.replace(/'/g, "'\\''")}'\n`;
      emulator.serial0_send(cmd);
      setStatus("ready", `Synced ${cleanPath} (${bytes.byteLength} B)`);
      return { method: "serial", path: cleanPath };
    }

    function onStatus(cb) {
      if (typeof cb === "function") listeners.add(cb);
      cb({ state, statusText, cacheLabel, progress, has9p, lastError, manifest });
      return () => listeners.delete(cb);
    }

    function onSerialOutput(cb) {
      if (typeof cb === "function") serialOutputListeners.add(cb);
      return () => serialOutputListeners.delete(cb);
    }

    return {
      envName: key,
      boot,
      saveState,
      resetVm,
      syncFile,
      sendSerial,
      rewriteScreenForIL,
      ensureTerminal,
      onStatus,
      onSerialOutput,
      getState: () => ({ state, statusText, cacheLabel, progress, has9p, lastError, manifest }),
      isReady: () => state === "ready" && Boolean(emulator),
    };
  }

  function getSession(envName, overrides) {
    const key = envName || "page";
    if (!sessions.has(key)) {
      sessions.set(key, createSession(key, overrides));
    }
    return sessions.get(key);
  }

  return {
    DEFAULT_CACHE_NAME,
    DEFAULT_DB_NAME,
    DEFAULT_DB_STORE,
    DEFAULT_MEMORY_SIZE,
    getSession,
    resolveConfig,
    buildV86Options,
    fetchCachedArrayBuffer,
    idbGet,
    idbSet,
    idbDelete,
    formatBytes,
    stripAnsi,
    utf8ToBase64,
  };
});
