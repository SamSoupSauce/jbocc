/*
 * Coordinator-owned in-memory Virtual Filesystem (JB-OCC-WEB-003).
 *
 * Lives on the main thread (outside disposable Web Workers) so calling
 * worker.terminate() on a runaway run NEVER destroys previously committed files.
 * Works in both browsers (window.JboVfs) and Node.js (module.exports).
 */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.JboVfs = factory();
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  const DEFAULT_MAX_BYTES = 4 * 1024 * 1024; // 4 MB VFS cap

  function normalizePath(path, cwd) {
    const base = path && path.startsWith("/") ? path : `${cwd || "/"}/${path || ""}`;
    const parts = base.split("/");
    const out = [];
    for (const p of parts) {
      if (!p || p === ".") continue;
      if (p === "..") out.pop();
      else out.push(p);
    }
    return "/" + out.join("/");
  }

  class JboVfs {
    constructor(opts) {
      const o = opts || {};
      this.maxBytes = typeof o.maxBytes === "number" ? o.maxBytes : DEFAULT_MAX_BYTES;
      this.files = new Map();
      this.dirs = new Set(["/"]);
      this.cwd = "/";
      this.lastExitCode = 0;
      this._initialSnapshot = o.initial ? this._cloneSnapshot(o.initial) : this.snapshot();
      this._queue = Promise.resolve();
    }

    _cloneSnapshot(snap) {
      const files = {};
      if (snap && snap.files) {
        for (const [k, v] of Object.entries(snap.files)) files[k] = String(v);
      }
      const dirs = Array.isArray(snap && snap.dirs) ? snap.dirs.slice() : ["/"];
      return { files, dirs, cwd: (snap && snap.cwd) || "/" };
    }

    totalBytes() {
      let total = 0;
      for (const v of this.files.values()) total += v.length;
      return total;
    }

    _ensureParents(fullPath) {
      const parts = fullPath.split("/").filter(Boolean);
      let cur = "";
      for (let i = 0; i < parts.length - 1; i++) {
        cur += "/" + parts[i];
        this.dirs.add(cur);
      }
    }

    writeFile(path, content) {
      const p = normalizePath(path, this.cwd);
      const str = String(content);
      const prev = this.files.has(p) ? this.files.get(p).length : 0;
      if (this.totalBytes() - prev + str.length > this.maxBytes) {
        throw new Error(`VFS quota exceeded (${this.maxBytes} bytes max)`);
      }
      this._ensureParents(p);
      this.files.set(p, str);
      return p;
    }

    readFile(path) {
      const p = normalizePath(path, this.cwd);
      if (!this.files.has(p)) throw new Error(`No such file: ${p}`);
      return this.files.get(p);
    }

    exists(path) {
      const p = normalizePath(path, this.cwd);
      return this.files.has(p) || this.dirs.has(p);
    }

    mkdir(path) {
      const p = normalizePath(path, this.cwd);
      this._ensureParents(p + "/_");
      this.dirs.add(p);
      return p;
    }

    deletePath(path) {
      const p = normalizePath(path, this.cwd);
      if (this.files.delete(p)) return true;
      if (p !== "/" && this.dirs.has(p)) {
        const prefix = p + "/";
        for (const k of Array.from(this.files.keys())) {
          if (k.startsWith(prefix)) this.files.delete(k);
        }
        for (const d of Array.from(this.dirs)) {
          if (d === p || d.startsWith(prefix)) this.dirs.delete(d);
        }
        return true;
      }
      return false;
    }

    copy(src, dst) {
      const content = this.readFile(src);
      return this.writeFile(dst, content);
    }

    move(src, dst) {
      const p = this.copy(src, dst);
      this.deletePath(src);
      return p;
    }

    listDir(path) {
      const dir = normalizePath(path || this.cwd, this.cwd);
      if (!this.dirs.has(dir)) throw new Error(`No such directory: ${dir}`);
      const prefix = dir === "/" ? "/" : dir + "/";
      const names = new Set();
      for (const k of this.files.keys()) {
        if (k.startsWith(prefix)) {
          const rest = k.slice(prefix.length);
          names.add(rest.includes("/") ? rest.slice(0, rest.indexOf("/")) + "/" : rest);
        }
      }
      for (const d of this.dirs) {
        if (d !== dir && d.startsWith(prefix)) {
          const rest = d.slice(prefix.length);
          const first = rest.includes("/") ? rest.slice(0, rest.indexOf("/")) : rest;
          if (first) names.add(first + "/");
        }
      }
      return Array.from(names).sort();
    }

    snapshot() {
      const files = {};
      for (const [k, v] of this.files.entries()) files[k] = v;
      return { files, dirs: Array.from(this.dirs).sort(), cwd: this.cwd };
    }

    applyDiff(diff) {
      if (!diff) return;
      if (Array.isArray(diff.deletes)) {
        for (const p of diff.deletes) this.deletePath(p);
      }
      if (Array.isArray(diff.dirs)) {
        for (const d of diff.dirs) this.mkdir(d);
      }
      if (diff.writes) {
        for (const [k, v] of Object.entries(diff.writes)) this.writeFile(k, v);
      }
      if (typeof diff.cwd === "string") this.cwd = normalizePath(diff.cwd, "/");
    }

    reset(snapshot) {
      const snap = this._cloneSnapshot(snapshot || this._initialSnapshot);
      this.files.clear();
      this.dirs = new Set(snap.dirs.length ? snap.dirs : ["/"]);
      this.dirs.add("/");
      for (const [k, v] of Object.entries(snap.files)) this.files.set(k, v);
      this.cwd = snap.cwd || "/";
      this.lastExitCode = 0;
    }

    /** Serialize async commands within a shared environment to avoid races. */
    enqueue(fn) {
      const run = () => Promise.resolve().then(fn);
      const next = this._queue.then(run, run);
      this._queue = next.catch(() => {});
      return next;
    }
  }

  JboVfs.DEFAULT_MAX_BYTES = DEFAULT_MAX_BYTES;
  JboVfs.normalizePath = normalizePath;
  return JboVfs;
});
