/*
 * Plain HTML/CSS/JS Single-Page Application (SPA) router for the jbocc wiki.
 *
 * Keeps the Alpine Linux (v86) console dock permanently mounted outside
 * #spa-content so clicking links or switching examples never reloads the page
 * or restarts the VM. Also:
 *   - Loads individual theme CSS files from themes/*.css
 *   - Auto-boots the Alpine Linux console by default
 *   - Automatically `cd`s into /workspace/examples/<name> when viewing an example
 *   - Live-rewrites the visible terminal screen when the IL changes without
 *     resetting the VM or the active example
 */
(function () {
  "use strict";

  const THEME_STORAGE_KEY = "jbocc_spa_theme";
  const pageCache = new Map();
  let manifest = { pages: [], nav: [] };
  let activeSlug = "index";
  let activeExample = null;
  let vmSession = null;
  let pendingExampleCd = null;

  const themeLink = document.getElementById("spa-theme-css");
  const themeSelect = document.getElementById("spa-theme-select");
  const menuBtn = document.getElementById("spa-menu-btn");
  const sidebar = document.getElementById("spa-sidebar");
  const navEl = document.getElementById("spa-nav");
  const searchInput = document.getElementById("spa-search");
  const pageTitleEl = document.getElementById("spa-page-title");
  const mainEl = document.getElementById("spa-main");
  const contentEl = document.getElementById("spa-content");

  const dockEl = document.getElementById("spa-vm-dock");
  const dockStatus = document.getElementById("dock-vm-status");
  const dockCache = document.getElementById("dock-vm-cache");
  const dockSettingsBtn = document.getElementById("dock-vm-settings-btn");
  const dockSettingsMenu = document.getElementById("dock-vm-settings-menu");
  const dockReset = document.getElementById("dock-vm-reset");
  const dockToggle = document.getElementById("dock-vm-toggle");
  const dockProgress = document.getElementById("dock-vm-progress");
  const dockProgressFill = document.getElementById("dock-vm-progress-fill");
  const dockTerm = document.getElementById("dock-vm-term");

  /* ---------- Themes (individual CSS files in themes/) ---------- */

  async function initThemes() {
    let themes = [{ id: "slate", name: "Slate (Dark)", css: "themes/slate.css" }];
    try {
      const res = await fetch("themes/index.json");
      if (res.ok) themes = await res.json();
    } catch (_) {}

    let saved = "slate";
    try { saved = localStorage.getItem(THEME_STORAGE_KEY) || "slate"; } catch (_) {}
    if (!themes.some((t) => t.id === saved)) saved = themes[0].id;

    themeSelect.innerHTML = "";
    for (const t of themes) {
      const opt = document.createElement("option");
      opt.value = t.id;
      opt.textContent = t.name;
      themeSelect.appendChild(opt);
    }

    function applyTheme(id) {
      const found = themes.find((t) => t.id === id) || themes[0];
      themeLink.setAttribute("href", found.css);
      themeSelect.value = found.id;
      try { localStorage.setItem(THEME_STORAGE_KEY, found.id); } catch (_) {}
    }

    applyTheme(saved);
    themeSelect.addEventListener("change", () => applyTheme(themeSelect.value));
  }

  /* ---------- Persistent Alpine Linux console dock ---------- */

  function cdToExampleInVm(exampleName) {
    const safe = exampleName ? String(exampleName).replace(/[^A-Za-z0-9_.-]/g, "") : "";
    const targetDir = safe ? `/workspace/examples/${safe}` : "/workspace";
    if (!vmSession || !vmSession.isReady()) {
      pendingExampleCd = safe || "__workspace__";
      return;
    }
    pendingExampleCd = null;
    vmSession.sendSerial(`cd ${targetDir} 2>/dev/null || cd /workspace\n`);
  }

  function getActiveTargetPath() {
    if (activeExample) {
      const safe = String(activeExample).replace(/[^A-Za-z0-9_.-]/g, "");
      return { dir: `/workspace/examples/${safe}`, file: `${safe}.jbo`, full: `/workspace/examples/${safe}/${safe}.jbo` };
    }
    return { dir: "/workspace", file: "main.jbo", full: "/workspace/main.jbo" };
  }

  function setUiBusy(busy) {
    dockEl.classList.toggle("is-busy", busy);
    document.querySelectorAll(".jbo-pg").forEach((pg) => {
      pg.classList.toggle("is-busy", busy);
      const runBtn = pg.querySelector(".jbo-pg-run");
      if (runBtn) runBtn.disabled = busy;
    });
  }

  async function runInConsole(source, ilCode) {
    if (!vmSession || !vmSession.isReady()) {
      dockStatus.dataset.state = "error";
      dockStatus.textContent = "Alpine Linux Bash is still loading…";
      return false;
    }
    const target = getActiveTargetPath();
    await vmSession.syncFile(target.full, source);
    const ilFlag = ilCode && ilCode === "en" ? "-il en " : "";
    vmSession.sendSerial(`cd ${target.dir} 2>/dev/null || cd /workspace\njbocc ${ilFlag}--run ${target.file}\n`);
    return true;
  }

  let bgSyncTimer = null;

  function syncActiveCode(source, immediate) {
    if (!vmSession || !vmSession.isReady()) return;
    const run = () => {
      const target = getActiveTargetPath();
      vmSession.syncFile(target.full, source).catch(() => {});
    };
    if (bgSyncTimer) clearTimeout(bgSyncTimer);
    if (immediate) {
      bgSyncTimer = null;
      run();
    } else {
      bgSyncTimer = setTimeout(() => {
        bgSyncTimer = null;
        run();
      }, 450);
    }
  }

  window.JboSpa = {
    cdToActiveExample: () => cdToExampleInVm(activeExample),
    getActiveExample: () => activeExample,
    syncActiveCode,
    runInConsole,
    isVmReady: () => Boolean(vmSession && vmSession.isReady()),
    isVmBusy: () => {
      if (!vmSession) return true;
      const st = vmSession.getState().state;
      return st === "loading" || st === "booting";
    },
    setUiBusy,
  };

  function initPersistentVm() {
    if (!window.JboVM) {
      dockStatus.dataset.state = "error";
      dockStatus.textContent = "jbo-vm.js failed to load.";
      return;
    }

    vmSession = window.JboVM.getSession("page");
    vmSession.onStatus((info) => {
      dockStatus.dataset.state = info.state;
      dockStatus.textContent = info.statusText;
      if (info.cacheLabel) {
        dockCache.hidden = false;
        dockCache.textContent = info.cacheLabel;
      } else {
        dockCache.hidden = true;
      }
      const busy = info.state === "loading" || info.state === "booting";
      dockProgress.hidden = !busy;
      if (busy) dockProgressFill.style.width = `${Math.max(4, Math.min(100, info.progress || 0))}%`;
      const ready = info.state === "ready";
      setUiBusy(busy);
      if (ready && pendingExampleCd) {
        const target = pendingExampleCd === "__workspace__" ? null : pendingExampleCd;
        pendingExampleCd = null;
        cdToExampleInVm(target);
      }
    });

    // Load and auto-start the Alpine Linux console by default
    vmSession.boot(dockTerm).catch(() => {});

    function setSettingsOpen(open) {
      dockSettingsMenu.hidden = !open;
      dockSettingsBtn.setAttribute("aria-expanded", open ? "true" : "false");
    }

    dockSettingsBtn.addEventListener("click", (e) => {
      e.stopPropagation();
      setSettingsOpen(dockSettingsMenu.hidden);
    });

    document.addEventListener("click", (e) => {
      if (!dockSettingsMenu.hidden && !e.target.closest(".spa-vm-settings")) {
        setSettingsOpen(false);
      }
    });

    document.addEventListener("keydown", (e) => {
      if (e.key === "Escape" && !dockSettingsMenu.hidden) {
        setSettingsOpen(false);
      }
    });

    dockReset.addEventListener("click", () => {
      setSettingsOpen(false);
      vmSession.resetVm(dockTerm).catch(() => {});
    });

    dockToggle.addEventListener("click", () => {
      const collapsed = dockEl.classList.toggle("is-collapsed");
      dockToggle.textContent = collapsed ? "^" : "v";
      const label = collapsed ? "Expand console" : "Collapse console";
      dockToggle.setAttribute("aria-label", label);
      dockToggle.setAttribute("title", label);
      dockToggle.setAttribute("aria-expanded", collapsed ? "false" : "true");
    });

    // Live-rewrite the displayed console screen when the IL changes
    // without rebooting the VM or resetting the current example.
    if (window.JboIL && typeof window.JboIL.onChange === "function") {
      window.JboIL.onChange((code, langData) => {
        if (vmSession && typeof vmSession.rewriteScreenForIL === "function") {
          vmSession.rewriteScreenForIL(code, langData);
        }
      });
    }
  }

  /* ---------- Sidebar nav & search ---------- */

  function renderNav(filterText) {
    const q = String(filterText || "").trim().toLowerCase();
    navEl.innerHTML = "";
    for (const group of manifest.nav || []) {
      const items = (group.items || []).filter((it) => {
        if (!q) return true;
        return (
          it.title.toLowerCase().includes(q) ||
          it.slug.toLowerCase().includes(q) ||
          (it.search || "").toLowerCase().includes(q)
        );
      });
      if (!items.length) continue;

      const sec = document.createElement("div");
      sec.className = "spa-nav-group";
      const h = document.createElement("div");
      h.className = "spa-nav-heading";
      h.textContent = group.title;
      sec.appendChild(h);

      const ul = document.createElement("ul");
      ul.className = "spa-nav-list";
      for (const it of items) {
        const li = document.createElement("li");
        const a = document.createElement("a");
        a.className = "spa-nav-link" + (it.slug === activeSlug ? " is-active" : "");
        a.href = `#/${it.slug}`;
        a.dataset.slug = it.slug;
        a.textContent = it.title;
        li.appendChild(a);
        ul.appendChild(li);
      }
      sec.appendChild(ul);
      navEl.appendChild(sec);
    }
  }

  function updateActiveNav() {
    navEl.querySelectorAll(".spa-nav-link").forEach((a) => {
      a.classList.toggle("is-active", a.dataset.slug === activeSlug);
    });
  }

  /* ---------- SPA routing (never reloads page) ---------- */

  function normalizeSlug(raw) {
    let s = String(raw || "").trim();
    s = s.replace(/^#\/?/, "").replace(/^\/+/, "").replace(/\/+$/, "");
    if (!s || s === "Home") return "index";
    if (s.endsWith(".md")) s = s.slice(0, -3);
    if (s.endsWith(".html")) s = s.slice(0, -5);
    return s;
  }

  async function loadPage(slug) {
    const clean = normalizeSlug(slug);
    activeSlug = clean;
    activeExample = clean.startsWith("examples/") ? clean.slice("examples/".length) : null;

    const meta = (manifest.pages || []).find((p) => p.slug === clean);
    pageTitleEl.textContent = (meta && meta.title) || clean;
    document.title = `${pageTitleEl.textContent} — jbocc`;
    updateActiveNav();

    // Navigate the live Alpine console into the selected example directory
    if (activeExample) {
      cdToExampleInVm(activeExample);
    }

    let html = pageCache.get(clean);
    if (!html) {
      contentEl.innerHTML = `<p class="spa-loading">Loading ${clean}…</p>`;
      try {
        const res = await fetch(`pages/${clean}.html`);
        if (!res.ok) throw new Error(`HTTP ${res.status}`);
        html = await res.text();
        pageCache.set(clean, html);
      } catch (err) {
        contentEl.innerHTML = `<h1>Page not found</h1><p>Could not load <code>${clean}</code>. <a href="#/index">Return Home</a></p>`;
        return;
      }
    }

    contentEl.innerHTML = html;
    mainEl.scrollTop = 0;

    // Re-run syntax highlighting and attach interactive playgrounds inside #spa-content
    if (window.JboIL && typeof window.JboIL.applyLanguage === "function") {
      window.JboIL.applyLanguage(window.JboIL.getLanguage());
    }
    if (window.JboPlayground && typeof window.JboPlayground.init === "function") {
      window.JboPlayground.init(contentEl);
    }
    if (vmSession) {
      const st = vmSession.getState().state;
      setUiBusy(st === "loading" || st === "booting");
    }
  }

  function navigateTo(slug) {
    const clean = normalizeSlug(slug);
    const targetHash = `#/${clean}`;
    if (window.location.hash !== targetHash) {
      window.history.pushState(null, "", targetHash);
    }
    loadPage(clean);
  }

  // Intercept ALL internal wiki links so the browser never leaves the SPA
  document.addEventListener("click", (e) => {
    const a = e.target.closest("a[href]");
    if (!a) return;
    if (a.target === "_blank" || e.ctrlKey || e.metaKey || e.shiftKey || e.altKey) return;
    const href = a.getAttribute("href") || "";
    if (/^(https?:|mailto:|tel:)/i.test(href)) return;
    if (href.startsWith("#/")) {
      e.preventDefault();
      navigateTo(href);
      return;
    }
    if (href.startsWith("#")) return;
    // Any other relative link stays inside the SPA
    e.preventDefault();
    navigateTo(href);
  });

  window.addEventListener("popstate", () => loadPage(window.location.hash));
  window.addEventListener("hashchange", () => loadPage(window.location.hash));

  menuBtn.addEventListener("click", () => {
    const collapsed = sidebar.classList.toggle("is-collapsed");
    menuBtn.setAttribute("aria-expanded", collapsed ? "false" : "true");
  });

  searchInput.addEventListener("input", () => renderNav(searchInput.value));

  async function init() {
    initThemes();
    try {
      const res = await fetch("pages/manifest.json");
      if (res.ok) manifest = await res.json();
    } catch (_) {}
    renderNav("");
    initPersistentVm();
    const initial = window.location.hash ? normalizeSlug(window.location.hash) : "index";
    await loadPage(initial);
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
