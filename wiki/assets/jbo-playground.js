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
    const editing = true;
    let outMode = "run";
    let activeIlCode = window.JboIL ? window.JboIL.getLanguage() : "jbo";
    let activeIlData = null;

    let acMatches = [];
    let acIndex = 0;
    let acRange = null; // { start, end }
    let acBlurTimer = null;

    const wrap = document.createElement("div");
    wrap.className = "jbo-pg jbo-pg-editing";
    wrap.setAttribute("role", "region");
    wrap.setAttribute("aria-label", `Interactive jbocc example ${index + 1} (env: ${envName})`);

    const hasDock = Boolean(document.getElementById("spa-vm-dock"));
    const toolbar = document.createElement("div");
    toolbar.className = "jbo-pg-bar";
    toolbar.innerHTML =
      `<span class="jbo-pg-badge">env: ${envName}</span>` +
      `<span class="jbo-pg-il-badge" aria-live="polite">IL: ${activeIlCode}</span>` +
      `<button type="button" class="jbo-pg-run" aria-label="Run example">Run</button>` +
      `<button type="button" class="jbo-pg-stop" aria-label="Stop running example" disabled>Stop</button>` +
      `<button type="button" class="jbo-pg-reset-ex" aria-label="Reset this example editor">Reset</button>` +
      (hasDock
        ? ""
        : `<button type="button" class="jbo-pg-reset-env" aria-label="Reset shared environment and VFS">Reset VFS</button>` +
          `<button type="button" class="jbo-pg-shell-toggle" aria-label="Toggle shell">Shell</button>` +
          `<button type="button" class="jbo-pg-vm-toggle" aria-label="Toggle Alpine Linux GNU Bash VM" aria-pressed="false">Alpine Bash</button>`);

    const codeWrap = document.createElement("div");
    codeWrap.className = "jbo-pg-codewrap";

    const gutter = document.createElement("div");
    gutter.className = "jbo-pg-gutter";
    gutter.setAttribute("aria-hidden", "true");

    const stage = document.createElement("div");
    stage.className = "jbo-pg-stage";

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
    editor.readOnly = false;
    editor.setAttribute("aria-label", "Editable jbocc source code");

    const acPopup = document.createElement("div");
    acPopup.className = "jbo-pg-ac";
    acPopup.hidden = true;
    acPopup.setAttribute("role", "listbox");
    acPopup.setAttribute("aria-label", "Autocomplete suggestions");

    stage.appendChild(hlPre);
    stage.appendChild(editor);
    stage.appendChild(acPopup);
    codeWrap.appendChild(gutter);
    codeWrap.appendChild(stage);

    const shellRow = document.createElement("div");
    shellRow.className = "jbo-pg-shell";
    shellRow.hidden = true;
    shellRow.innerHTML =
      `<input type="text" class="jbo-pg-shell-input" aria-label="Bash-subset shell command" placeholder="ls && cat main.jbo (subset shell — type 'help')" />` +
      `<button type="button" class="jbo-pg-shell-run">Exec</button>`;

    const expectedWrap = document.createElement("div");
    expectedWrap.className = "jbo-pg-expected-wrap";
    expectedWrap.hidden = true;
    const expectedLabel = document.createElement("div");
    expectedLabel.className = "jbo-pg-expected-label";
    expectedLabel.textContent = "Expected output";
    const out = document.createElement("pre");
    out.className = "jbo-pg-out";
    out.setAttribute("aria-live", "polite");
    expectedWrap.appendChild(expectedLabel);
    expectedWrap.appendChild(out);

    let canonicalExpected = preEl.dataset.expected !== undefined ? preEl.dataset.expected : null;

    function renderExpectedOutput() {
      if (canonicalExpected === null || canonicalExpected === "") {
        expectedWrap.hidden = true;
        return;
      }
      expectedWrap.hidden = false;
      const translated = (window.JboIL && activeIlData && activeIlCode !== "jbo")
        ? window.JboIL.remapSource(canonicalExpected, activeIlData)
        : canonicalExpected;
      out.textContent = translated;
    }

    const vmPanel = document.createElement("div");
    vmPanel.className = "jbo-vm-panel";
    vmPanel.hidden = true;
    vmPanel.innerHTML =
      `<div class="jbo-vm-bar">` +
        `<span class="jbo-vm-status" data-state="idle">Alpine Linux (GNU Bash) not started</span>` +
        `<span class="jbo-vm-cache-badge" hidden></span>` +
        `<button type="button" class="jbo-vm-sync" disabled>Sync Code</button>` +
        `<button type="button" class="jbo-vm-save" disabled>Save State</button>` +
        `<button type="button" class="jbo-vm-reset">Reset VM</button>` +
      `</div>` +
      `<div class="jbo-vm-progress" hidden><div class="jbo-vm-progress-fill"></div></div>` +
      `<div class="jbo-vm-term" aria-label="Alpine Linux GNU Bash terminal"></div>`;

    const ilBadge = toolbar.querySelector(".jbo-pg-il-badge");
    const btnRun = toolbar.querySelector(".jbo-pg-run");
    const btnStop = toolbar.querySelector(".jbo-pg-stop");
    const btnResetEx = toolbar.querySelector(".jbo-pg-reset-ex");
    const btnResetEnv = toolbar.querySelector(".jbo-pg-reset-env");
    const btnShell = toolbar.querySelector(".jbo-pg-shell-toggle");
    const btnVm = toolbar.querySelector(".jbo-pg-vm-toggle");
    const shellInput = shellRow.querySelector(".jbo-pg-shell-input");
    const shellRun = shellRow.querySelector(".jbo-pg-shell-run");
    const vmStatus = vmPanel.querySelector(".jbo-vm-status");
    const vmCacheBadge = vmPanel.querySelector(".jbo-vm-cache-badge");
    const vmSyncBtn = vmPanel.querySelector(".jbo-vm-sync");
    const vmSaveBtn = vmPanel.querySelector(".jbo-vm-save");
    const vmResetBtn = vmPanel.querySelector(".jbo-vm-reset");
    const vmProgress = vmPanel.querySelector(".jbo-vm-progress");
    const vmProgressFill = vmPanel.querySelector(".jbo-vm-progress-fill");
    const vmTerm = vmPanel.querySelector(".jbo-vm-term");
    let vmSession = null;
    let vmUnsub = null;

    function syncGutter(text) {
      const count = Math.max(1, String(text || "").split("\n").length);
      const nums = [];
      for (let i = 1; i <= count; i++) nums.push(String(i));
      gutter.textContent = nums.join("\n");
    }

    function syncHighlight() {
      const text = editor.value;
      if (window.JboIL && window.JboIL.highlightHtml) {
        hlCode.innerHTML = window.JboIL.highlightHtml(text, activeIlData) + (text.endsWith("\n") ? " " : "");
      } else {
        hlCode.textContent = text;
      }
      syncGutter(text);
      editor.rows = Math.min(20, Math.max(3, text.split("\n").length));
    }

    function hideAutocomplete() {
      acMatches = [];
      acIndex = 0;
      acRange = null;
      acPopup.hidden = true;
      acPopup.innerHTML = "";
    }

    function getLocalIdentifiers(text) {
      const ids = new Set();
      const re = /(?:\.[A-Za-z_][A-Za-z0-9_']*|[A-Za-z_][A-Za-z0-9_']*)/g;
      let m;
      while ((m = re.exec(text)) !== null) {
        if (m[0].length >= 2) ids.add(m[0]);
      }
      return ids;
    }

    function updateAutocomplete() {
      if (!editing || editor.selectionStart !== editor.selectionEnd) {
        hideAutocomplete();
        return;
      }
      const pos = editor.selectionStart;
      const text = editor.value;
      const after = text[pos];
      if (after && /[A-Za-z0-9_']/.test(after)) {
        hideAutocomplete();
        return;
      }
      const before = text.slice(0, pos);
      const match = before.match(/(\.[A-Za-z_][A-Za-z0-9_']*|[A-Za-z_][A-Za-z0-9_']*)$/);
      if (!match) {
        hideAutocomplete();
        return;
      }
      const prefix = match[1];
      if (prefix.length < 2 && !prefix.startsWith(".")) {
        hideAutocomplete();
        return;
      }
      const lowPrefix = prefix.toLowerCase();

      const langWords = (window.JboIL && window.JboIL.getCompletions)
        ? window.JboIL.getCompletions(activeIlData)
        : [];
      const localWords = Array.from(getLocalIdentifiers(text));
      const langSet = new Set(langWords);
      const pool = Array.from(new Set([...langWords, ...localWords]));

      const matches = pool
        .filter((w) => w.toLowerCase().startsWith(lowPrefix) && w !== prefix && w.toLowerCase() !== lowPrefix)
        .sort((a, b) => {
          const aExact = a.startsWith(prefix) ? 0 : 1;
          const bExact = b.startsWith(prefix) ? 0 : 1;
          if (aExact !== bExact) return aExact - bExact;
          const aLang = langSet.has(a) ? 0 : 1;
          const bLang = langSet.has(b) ? 0 : 1;
          if (aLang !== bLang) return aLang - bLang;
          if (a.length !== b.length) return a.length - b.length;
          return a.localeCompare(b);
        })
        .slice(0, 6);

      if (!matches.length) {
        hideAutocomplete();
        return;
      }

      acMatches = matches;
      acIndex = 0;
      acRange = { start: pos - prefix.length, end: pos };

      // Position popup right beneath the caret line
      const linesBefore = before.split("\n");
      const lineIdx = linesBefore.length - 1;
      const col = linesBefore[lineIdx].length;
      const cs = window.getComputedStyle(editor);
      const fontSize = parseFloat(cs.fontSize) || 13;
      const lineHeight = parseFloat(cs.lineHeight) || fontSize * 1.5;
      const padTop = parseFloat(cs.paddingTop) || 10;
      const padLeft = parseFloat(cs.paddingLeft) || 12;
      const top = Math.max(0, (lineIdx + 1) * lineHeight - editor.scrollTop + padTop);
      const approxCharW = fontSize * 0.6;
      const maxLeft = Math.max(0, stage.clientWidth - 160);
      const left = Math.min(maxLeft, Math.max(0, col * approxCharW - editor.scrollLeft + padLeft));

      acPopup.style.top = `${top}px`;
      acPopup.style.left = `${left}px`;
      renderAutocomplete();
      acPopup.hidden = false;
    }

    function renderAutocomplete() {
      acPopup.innerHTML = "";
      acMatches.forEach((word, i) => {
        const item = document.createElement("div");
        item.className = "jbo-pg-ac-item" + (i === acIndex ? " is-active" : "");
        item.setAttribute("role", "option");
        item.setAttribute("aria-selected", i === acIndex ? "true" : "false");
        const label = document.createElement("span");
        label.textContent = word;
        item.appendChild(label);
        if (i === acIndex) {
          const hint = document.createElement("span");
          hint.className = "jbo-pg-ac-hint";
          hint.textContent = "Tab";
          item.appendChild(hint);
        }
        item.addEventListener("mousedown", (e) => {
          e.preventDefault();
          acceptAutocomplete(i);
        });
        acPopup.appendChild(item);
      });
    }

    function acceptAutocomplete(index) {
      if (!acRange || !acMatches.length) return false;
      const chosen = acMatches[typeof index === "number" ? index : acIndex];
      if (!chosen) return false;
      const text = editor.value;
      const next = text.slice(0, acRange.start) + chosen + text.slice(acRange.end);
      const caret = acRange.start + chosen.length;
      editor.value = next;
      editor.setSelectionRange(caret, caret);
      editorDirty = true;
      syncHighlight();
      hideAutocomplete();
      return true;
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
      hideAutocomplete();
      renderExpectedOutput();
    }

    if (window.JboIL) {
      window.JboIL.getLangData(activeIlCode).then((data) => applyIlToEditor(activeIlCode, data, true));
      window.JboIL.onChange((code, data) => applyIlToEditor(code, data, false));
    } else {
      syncHighlight();
      renderExpectedOutput();
    }

    // In SPA mode, compute static expected output once in the background
    if (hasDock && canonicalExpected === null) {
      env.vfs.enqueue(async () => {
        try {
          const res = await runInWorker(env, {
            mode: "compile-run",
            source: originalSource,
            ilCode: "jbo",
            args: ["--max-memory", String(LIMITS.maxMemoryBytes)],
          });
          if (res && res.exitCode === 0 && res.stdout) {
            canonicalExpected = res.stdout.replace(/\n$/, "");
            renderExpectedOutput();
          }
        } catch (_) {}
      });
    } else if (canonicalExpected !== null) {
      renderExpectedOutput();
    }

    editor.addEventListener("input", () => {
      editorDirty = true;
      syncHighlight();
      updateAutocomplete();
      if (hasDock && window.JboSpa && typeof window.JboSpa.syncActiveCode === "function") {
        window.JboSpa.syncActiveCode(editor.value, false);
      }
    });
    editor.addEventListener("scroll", () => {
      hlPre.scrollTop = editor.scrollTop;
      hlPre.scrollLeft = editor.scrollLeft;
      gutter.scrollTop = editor.scrollTop;
      if (!acPopup.hidden) hideAutocomplete();
    });
    editor.addEventListener("click", () => {
      if (editing) hideAutocomplete();
    });
    editor.addEventListener("blur", () => {
      if (acBlurTimer) clearTimeout(acBlurTimer);
      acBlurTimer = setTimeout(hideAutocomplete, 120);
    });
    editor.addEventListener("focus", () => {
      if (acBlurTimer) { clearTimeout(acBlurTimer); acBlurTimer = null; }
    });

    function formatResultLines(res) {
      const lines = [];
      if (res.stdout) lines.push(res.stdout.replace(/\n$/, ""));
      if (res.stderr) lines.push(`[stderr]\n${res.stderr.replace(/\n$/, "")}`);
      lines.push(`[exit ${res.exitCode}${res.truncated ? " · truncated" : ""}]`);
      return lines.join("\n");
    }

    function renderResult(res) {
      out.hidden = false;
      outMode = "run";
      out.textContent = formatResultLines(res);
      out.scrollTop = out.scrollHeight;
    }

    function appendShellEntry(promptLine, res) {
      out.hidden = false;
      const entry = `${promptLine}\n${formatResultLines(res)}`;
      if (outMode === "shell" && out.textContent) {
        out.textContent += "\n\n" + entry;
      } else {
        out.textContent = entry;
      }
      outMode = "shell";
      out.scrollTop = out.scrollHeight;
    }

    async function doRun() {
      // In SPA mode, Run executes the code directly inside the live Alpine Bash console
      if (hasDock && window.JboSpa && typeof window.JboSpa.runInConsole === "function") {
        btnRun.disabled = true;
        wrap.classList.add("is-busy");
        try {
          await window.JboSpa.runInConsole(editor.value, activeIlCode);
        } finally {
          const vmBusy = typeof window.JboSpa.isVmBusy === "function" && window.JboSpa.isVmBusy();
          btnRun.disabled = vmBusy;
          wrap.classList.toggle("is-busy", vmBusy);
        }
        return;
      }

      btnRun.disabled = true;
      btnStop.disabled = false;
      wrap.classList.add("is-busy");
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
        wrap.classList.remove("is-busy");
      }
    }

    async function doShell() {
      const line = shellInput.value.trim();
      if (!line) return;
      shellInput.value = "";
      if (line === "clear") {
        out.textContent = "";
        out.hidden = false;
        outMode = "shell";
        return;
      }
      const cwdBefore = env.vfs.cwd || "/";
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
        appendShellEntry(`${cwdBefore}$ ${line}`, res);
      });
    }

    btnRun.addEventListener("click", doRun);
    btnStop.addEventListener("click", () => { if (env.activeCancel) env.activeCancel(); });
    btnResetEx.addEventListener("click", () => {
      applyIlToEditor(activeIlCode, activeIlData, true);
      if (hasDock) {
        renderExpectedOutput();
        if (window.JboSpa && typeof window.JboSpa.syncActiveCode === "function") {
          window.JboSpa.syncActiveCode(editor.value, true);
        }
      } else {
        expectedWrap.hidden = true;
      }
      outMode = "run";
    });
    if (btnResetEnv) {
      btnResetEnv.addEventListener("click", () => {
        if (env.activeCancel) env.activeCancel();
        env.vfs.reset();
        out.hidden = false;
        outMode = "run";
        out.textContent = `[environment '${envName}' reset to initial snapshot]`;
      });
    }
    if (btnShell) {
      btnShell.addEventListener("click", () => { shellRow.hidden = !shellRow.hidden; });
    }
    shellRun.addEventListener("click", doShell);
    shellInput.addEventListener("keydown", (e) => { if (e.key === "Enter") doShell(); });
    editor.addEventListener("keydown", (e) => {
      if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
        e.preventDefault();
        hideAutocomplete();
        doRun();
        return;
      }
      if (!editing) return;
      if (!acPopup.hidden) {
        if (e.key === "Tab") {
          e.preventDefault();
          acceptAutocomplete();
          return;
        }
        if (e.key === "ArrowDown") {
          e.preventDefault();
          acIndex = (acIndex + 1) % acMatches.length;
          renderAutocomplete();
          return;
        }
        if (e.key === "ArrowUp") {
          e.preventDefault();
          acIndex = (acIndex - 1 + acMatches.length) % acMatches.length;
          renderAutocomplete();
          return;
        }
        if (e.key === "Escape") {
          e.preventDefault();
          hideAutocomplete();
          return;
        }
      } else if (e.key === "Tab") {
        e.preventDefault();
        const start = editor.selectionStart;
        const end = editor.selectionEnd;
        const indent = "    ";
        editor.value = editor.value.slice(0, start) + indent + editor.value.slice(end);
        editor.setSelectionRange(start + indent.length, start + indent.length);
        editorDirty = true;
        syncHighlight();
      }
    });

    function attachVmSession() {
      if (!window.JboVM) {
        vmStatus.dataset.state = "error";
        vmStatus.textContent = "jbo-vm.js is not loaded.";
        return null;
      }
      if (!vmSession) {
        vmSession = window.JboVM.getSession(envName);
      }
      if (!vmUnsub) {
        vmUnsub = vmSession.onStatus((info) => {
          vmStatus.dataset.state = info.state;
          vmStatus.textContent = info.statusText;
          if (info.cacheLabel) {
            vmCacheBadge.hidden = false;
            vmCacheBadge.textContent = info.cacheLabel;
          } else {
            vmCacheBadge.hidden = true;
          }
          const busy = info.state === "loading" || info.state === "booting";
          vmProgress.hidden = !busy;
          if (busy) vmProgressFill.style.width = `${Math.max(4, Math.min(100, info.progress || 0))}%`;
          const ready = info.state === "ready";
          vmSyncBtn.disabled = !ready;
          vmSaveBtn.disabled = !ready;
        });
      }
      return vmSession;
    }

    if (btnVm) {
      btnVm.addEventListener("click", () => {
        const opening = vmPanel.hidden;
        vmPanel.hidden = !opening;
        btnVm.setAttribute("aria-pressed", opening ? "true" : "false");
        if (opening) {
          const s = attachVmSession();
          if (s && s.getState().state === "idle") {
            s.boot(vmTerm).catch(() => {});
          } else if (s) {
            s.ensureTerminal(vmTerm).catch(() => {});
          }
        }
      });
    }
    vmSyncBtn.addEventListener("click", () => {
      const s = attachVmSession();
      if (!s) return;
      s.syncFile(`/workspace/example_${index + 1}.jbo`, editor.value).catch((err) => {
        vmStatus.dataset.state = "error";
        vmStatus.textContent = err && err.message ? err.message : String(err);
      });
    });
    vmSaveBtn.addEventListener("click", () => {
      const s = attachVmSession();
      if (!s) return;
      s.saveState().catch((err) => {
        vmStatus.dataset.state = "error";
        vmStatus.textContent = err && err.message ? err.message : String(err);
      });
    });
    vmResetBtn.addEventListener("click", () => {
      const s = attachVmSession();
      if (!s) return;
      s.resetVm(vmTerm).catch(() => {});
    });

    wrap.appendChild(toolbar);
    wrap.appendChild(codeWrap);
    if (!hasDock) {
      wrap.appendChild(shellRow);
    }
    if (!hasDock) {
      wrap.appendChild(vmPanel);
    }
    preEl.classList.add("jbo-pg-replaced");
    preEl.insertAdjacentElement("afterend", wrap);

    // If a run-command <pre> box immediately follows this code block, dock
    // "Expected output" directly onto the bottom of that command box.
    const anchor = (preEl.parentElement && preEl.parentElement.classList.contains("language-jbo"))
      ? preEl.parentElement
      : preEl;
    const nextEl = anchor.nextElementSibling;
    const isCmdBox = nextEl && (
      nextEl.tagName === "PRE" || Boolean(nextEl.querySelector && nextEl.querySelector("pre"))
    ) && /\bjbocc\b/.test(nextEl.textContent || "");

    if (hasDock && isCmdBox) {
      const cmdPre = nextEl.tagName === "PRE" ? nextEl : nextEl.querySelector("pre");
      cmdPre.classList.add("jbo-pg-cmd-attached");
      expectedWrap.classList.add("jbo-pg-expected-detached");
      nextEl.insertAdjacentElement("afterend", expectedWrap);
    } else {
      wrap.appendChild(expectedWrap);
    }
  }

  function init(root) {
    if (!window.JboVfs || !window.JboShell) return;
    const scope = root && typeof root.querySelectorAll === "function" ? root : document;
    const blocks = scope.querySelectorAll(".language-jbo pre, pre.jbo");
    blocks.forEach((pre, idx) => attachPlayground(pre, idx));
  }

  window.JboPlayground = { init };

  if (typeof document$ !== "undefined") {
    document$.subscribe(() => init(document));
  } else if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", () => init(document));
  } else {
    init(document);
  }
})();
