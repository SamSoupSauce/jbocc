/*
 * Interactive documentation playground coordinator (JB-OCC-WEB-003).
 *
 * Manages shared page-level JboVfs environments (isolated by data-env if set),
 * serializes commands per environment, runs disposable Web Workers with 5s
 * timeout / Stop termination without ever destroying committed VFS state,
 * and exposes a lightweight Bash-compatible subset shell.
 */
(function () {
  "use strict";

  const LIMITS = {
    timeoutMs: 5000,
    maxOutputBytes: 64 * 1024,
    maxVfsBytes: 4 * 1024 * 1024,
    maxMemoryBytes: 16 * 1024 * 1024,
  };

  const scriptEl = document.currentScript ||
    Array.from(document.scripts).find((s) => (s.src || "").includes("jbo-playground.js"));
  const ASSETS_ROOT = scriptEl && scriptEl.src
    ? scriptEl.src.replace(/jbo-playground\.js(?:\?.*)?$/, "")
    : "/assets/";

  const envs = new Map();
  let nextReqId = 1;

  function getEnv(name) {
    const key = name || "page";
    if (!envs.has(key)) {
      envs.set(key, {
        name: key,
        vfs: new window.JboVfs({ maxBytes: LIMITS.maxVfsBytes }),
        activeWorker: null,
        activeCancel: null,
      });
    }
    return envs.get(key);
  }

  function runInWorker(env, payload) {
    return new Promise((resolve) => {
      let settled = false;
      const worker = new Worker(ASSETS_ROOT + "jbo-worker.js");
      env.activeWorker = worker;

      const timer = setTimeout(() => {
        finish({
          stdout: "",
          stderr: `[terminated: exceeded ${LIMITS.timeoutMs}ms timeout; committed VFS preserved]\n`,
          exitCode: 124,
          vfsDiff: null,
          truncated: true,
        });
      }, LIMITS.timeoutMs);

      function finish(res) {
        if (settled) return;
        settled = true;
        clearTimeout(timer);
        try { worker.terminate(); } catch (_) {}
        if (env.activeWorker === worker) env.activeWorker = null;
        if (env.activeCancel === cancel) env.activeCancel = null;
        resolve(res);
      }

      function cancel() {
        finish({
          stdout: "",
          stderr: "[stopped by user; committed VFS preserved]\n",
          exitCode: 130,
          vfsDiff: null,
          truncated: false,
        });
      }

      env.activeCancel = cancel;
      worker.onmessage = (ev) => finish(ev.data || { stdout: "", stderr: "", exitCode: 1, vfsDiff: null });
      worker.onerror = (err) =>
        finish({
          stdout: "",
          stderr: `Worker error: ${err && err.message ? err.message : "unknown"}\n`,
          exitCode: 1,
          vfsDiff: null,
        });

      const id = nextReqId++;
      worker.postMessage(Object.assign({
        id,
        wasmUrl: ASSETS_ROOT + "jbocc.wasm",
        vfsSnapshot: env.vfs.snapshot(),
        limits: LIMITS,
      }, payload));
    });
  }

  function attachPlayground(preEl, index) {
    if (preEl.dataset.jboPlaygroundAttached) return;
    preEl.dataset.jboPlaygroundAttached = "1";
    const codeEl = preEl.querySelector("code") || preEl;
    // Always read canonical Lojban source before IL remapping
    const originalSource = codeEl.dataset.jboSource !== undefined ? codeEl.dataset.jboSource : (codeEl.textContent || "");
    const envName = preEl.dataset.env || preEl.closest("[data-env]")?.dataset.env || "page";
    const env = getEnv(envName);

    let editorDirty = false;
    let activeIlCode = window.JboIL ? window.JboIL.getLanguage() : "jbo";
    let activeIlData = null;

    const wrap = document.createElement("div");
    wrap.className = "jbo-pg";
    wrap.setAttribute("role", "region");
    wrap.setAttribute("aria-label", `Interactive jbocc example ${index + 1} (env: ${envName})`);

    const toolbar = document.createElement("div");
    toolbar.className = "jbo-pg-bar";
    toolbar.innerHTML =
      `<span class="jbo-pg-badge">env: ${envName}</span>` +
      `<span class="jbo-pg-il-badge" aria-live="polite">IL: ${activeIlCode}</span>` +
      `<button type="button" class="jbo-pg-run" aria-label="Run example">Run</button>` +
      `<button type="button" class="jbo-pg-stop" aria-label="Stop running example" disabled>Stop</button>` +
      `<button type="button" class="jbo-pg-reset-ex" aria-label="Reset this example editor">Reset</button>` +
      `<button type="button" class="jbo-pg-reset-env" aria-label="Reset shared environment and VFS">Reset VFS</button>` +
      `<button type="button" class="jbo-pg-shell-toggle" aria-label="Toggle shell">Shell</button>`;

    const codeWrap = document.createElement("div");
    codeWrap.className = "jbo-pg-codewrap";

    const hlPre = document.createElement("pre");
    hlPre.className = "jbo-pg-hl";
    hlPre.setAttribute("aria-hidden", "true");
    const hlCode = document.createElement("code");
    hlPre.appendChild(hlCode);

    const editor = document.createElement("textarea");
    editor.className = "jbo-pg-editor";
    editor.value = originalSource;
    editor.rows = Math.min(20, Math.max(3, originalSource.split("\n").length));
    editor.spellcheck = false;
    editor.setAttribute("aria-label", "Editable jbocc source");

    codeWrap.appendChild(hlPre);
    codeWrap.appendChild(editor);

    const shellRow = document.createElement("div");
    shellRow.className = "jbo-pg-shell";
    shellRow.hidden = true;
    shellRow.innerHTML =
      `<input type="text" class="jbo-pg-shell-input" aria-label="Bash-subset shell command" placeholder="ls && cat main.jbo (subset shell — type 'help')" />` +
      `<button type="button" class="jbo-pg-shell-run">Exec</button>`;

    const out = document.createElement("pre");
    out.className = "jbo-pg-out";
    out.hidden = true;
    out.setAttribute("aria-live", "polite");

    const ilBadge = toolbar.querySelector(".jbo-pg-il-badge");
    const btnRun = toolbar.querySelector(".jbo-pg-run");
    const btnStop = toolbar.querySelector(".jbo-pg-stop");
    const btnResetEx = toolbar.querySelector(".jbo-pg-reset-ex");
    const btnResetEnv = toolbar.querySelector(".jbo-pg-reset-env");
    const btnShell = toolbar.querySelector(".jbo-pg-shell-toggle");
    const shellInput = shellRow.querySelector(".jbo-pg-shell-input");
    const shellRun = shellRow.querySelector(".jbo-pg-shell-run");

    function syncHighlight() {
      const text = editor.value;
      if (window.JboIL && window.JboIL.highlightHtml) {
        hlCode.innerHTML = window.JboIL.highlightHtml(text, activeIlData) + (text.endsWith("\n") ? " " : "");
      } else {
        hlCode.textContent = text;
      }
      editor.rows = Math.min(20, Math.max(3, text.split("\n").length));
    }

    function applyIlToEditor(code, langData, force) {
      activeIlCode = code || "jbo";
      activeIlData = langData || null;
      ilBadge.textContent = `IL: ${activeIlCode}`;
      if (force || !editorDirty) {
        editor.value = (window.JboIL && langData && activeIlCode !== "jbo")
          ? window.JboIL.remapSource(originalSource, langData)
          : originalSource;
        editorDirty = false;
      }
      syncHighlight();
    }

    if (window.JboIL) {
      window.JboIL.getLangData(activeIlCode).then((data) => applyIlToEditor(activeIlCode, data, true));
      window.JboIL.onChange((code, data) => applyIlToEditor(code, data, false));
    } else {
      syncHighlight();
    }

    editor.addEventListener("input", () => {
      editorDirty = true;
      syncHighlight();
    });
    editor.addEventListener("scroll", () => {
      hlPre.scrollTop = editor.scrollTop;
      hlPre.scrollLeft = editor.scrollLeft;
    });

    function renderResult(res) {
      out.hidden = false;
      const lines = [];
      if (res.stdout) lines.push(res.stdout.replace(/\n$/, ""));
      if (res.stderr) lines.push(`[stderr]\n${res.stderr.replace(/\n$/, "")}`);
      lines.push(`[exit ${res.exitCode}${res.truncated ? " · truncated" : ""}]`);
      out.textContent = lines.join("\n");
    }

    async function doRun() {
      btnRun.disabled = true;
      btnStop.disabled = false;
      try {
        await env.vfs.enqueue(async () => {
          const res = await runInWorker(env, {
            mode: "compile-run",
            source: editor.value,
            ilCode: activeIlCode,
            ilJson: activeIlCode !== "jbo" && activeIlCode !== "en" ? activeIlData : null,
            args: ["--max-memory", String(LIMITS.maxMemoryBytes)],
          });
          // Only commit VFS diff on clean completion; terminated workers return vfsDiff: null
          if (res.vfsDiff && res.exitCode === 0) env.vfs.applyDiff(res.vfsDiff);
          env.vfs.lastExitCode = res.exitCode;
          renderResult(res);
        });
      } finally {
        btnRun.disabled = false;
        btnStop.disabled = true;
      }
    }

    async function doShell() {
      const line = shellInput.value.trim();
      if (!line) return;
      await env.vfs.enqueue(async () => {
        const res = await window.JboShell.execLine(env.vfs, line, {
          maxOutputBytes: LIMITS.maxOutputBytes,
          runJbocc: async (args) =>
            runInWorker(env, {
              mode: "compile-run",
              args,
              source: editor.value,
              ilCode: activeIlCode,
              ilJson: activeIlCode !== "jbo" && activeIlCode !== "en" ? activeIlData : null,
            }),
        });
        renderResult(res);
      });
    }

    btnRun.addEventListener("click", doRun);
    btnStop.addEventListener("click", () => { if (env.activeCancel) env.activeCancel(); });
    btnResetEx.addEventListener("click", () => {
      applyIlToEditor(activeIlCode, activeIlData, true);
      out.hidden = true;
    });
    btnResetEnv.addEventListener("click", () => {
      if (env.activeCancel) env.activeCancel();
      env.vfs.reset();
      out.hidden = false;
      out.textContent = `[environment '${envName}' reset to initial snapshot]`;
    });
    btnShell.addEventListener("click", () => { shellRow.hidden = !shellRow.hidden; });
    shellRun.addEventListener("click", doShell);
    shellInput.addEventListener("keydown", (e) => { if (e.key === "Enter") doShell(); });
    editor.addEventListener("keydown", (e) => {
      if ((e.ctrlKey || e.metaKey) && e.key === "Enter") { e.preventDefault(); doRun(); }
    });

    wrap.appendChild(toolbar);
    wrap.appendChild(codeWrap);
    wrap.appendChild(shellRow);
    wrap.appendChild(out);
    preEl.classList.add("jbo-pg-replaced");
    preEl.insertAdjacentElement("afterend", wrap);
  }

  function init() {
    if (!window.JboVfs || !window.JboShell) return;
    const blocks = document.querySelectorAll(".language-jbo pre, pre.jbo");
    blocks.forEach((pre, idx) => attachPlayground(pre, idx));
  }

  if (typeof document$ !== "undefined") {
    document$.subscribe(init);
  } else if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
