(function () {
  const BASE_KEYWORDS = new Set([
    // Lojban
    "fancu", "minde", "cmima", "judri", "fasnu", "ca", "mrilu", "cpacu", "denpa",
    "kansa", "lanli", "tcidu", "ciska", "penmi", "ganlo", "pagbu", "kampu", "klesi",
    "gunma", "fanta", "ckaji", "censa", "binxo", "facki", "mei",
    "gasnu", "fanmo", "xruti", "ganai", "gi", "cabna", "ro", "vi",
    "rapli", "stura", "pamei", "cnino", "vasru", "liste", "porsi", "mapti",
    "jmina", "klani", "girzu", "pilno", "pe", "fi", "du", "jalge", "sevzi",
    "tu'e", "tu'u", "cusku", "lu", "li'u", "xu", "ma", "mi", "do", "ti", "ta",
    "tu", "prami", "pendo", "nelci", "citka", "na", "je", "ja", "se", "te",
    "ve", "xe", "be", "be'o", "ja'a", "je'a", "na'e", "no'e", "to'e", "test", "math",
    "sepi", "sumji", "vimcu", "pilji", "dilcu", "tenfa", "e",
    // English (-il en)
    "function", "func", "call", "element", "does", "end", "return", "returns", "if", "then",
    "while", "for", "in", "loop", "struct", "has", "operator", "new", "contains",
    "size", "array", "list", "map", "append", "len", "package", "use", "of",
    "on", "to", "is", "self", "print", "say", "nothing", "void",
    "expects", "plus", "minus", "times", "divided", "by", "exponent", "and", "or", "not", "with", "address",
    "event", "when", "emit", "receives", "deferred",
    "thread", "poll", "read", "write", "join", "close", "segment", "any", "type",
    "union", "optional", "field", "default", "mutable", "observable", "as"
  ]);

  const BASE_TYPES = new Set([
    "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64",
    "f32", "f64", "namcu", "jetnu", "lerfu", "noda",
    "kampu", "klesi", "gunma", "fanta",
    "bool", "num", "str", "string", "int", "uint", "float", "double",
    "any", "type", "union", "optional", "nothing", "void"
  ]);

  const BOOLS = new Set(["true", "false", "yes", "no", "go'i", "jitfa"]);
  const TYPE_JBO_KEYS = new Set(["namcu", "jetnu", "lerfu", "noda", "kampu", "klesi", "gunma", "fanta"]);
  const JBO_CODE_SELECTOR = ".language-jbo code, code.language-jbo, pre.jbo code";
  const listeners = new Set();
  let currentCode = "jbo";

  const scriptEl = document.currentScript ||
    Array.from(document.scripts).find((s) => (s.src || "").includes("jbo-highlight.js"));
  const SITE_ROOT = scriptEl && scriptEl.src
    ? scriptEl.src.replace(/assets\/jbo-highlight\.js(?:\?.*)?$/, "")
    : "/";

  const STORAGE_KEY = "jbocc_il_code";
  const langCache = new Map();
  let langListPromise = null;
  let langList = [
    { code: "jbo", name: "Lojban", file: "jbo.json" },
    { code: "en", name: "English", file: "en.json" }
  ];

  function esc(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  function loadLangList() {
    if (langListPromise) return langListPromise;
    langListPromise = fetch(`${SITE_ROOT}lang/index.json`)
      .then((r) => (r.ok ? r.json() : null))
      .then((data) => {
        if (Array.isArray(data) && data.length > 0) langList = data;
        return langList;
      })
      .catch(() => langList);
    return langListPromise;
  }

  function loadLangJson(code) {
    if (langCache.has(code)) return Promise.resolve(langCache.get(code));
    const entry = langList.find((l) => l.code === code) || { code, file: `${code}.json` };
    return fetch(`${SITE_ROOT}lang/${entry.file}`)
      .then((r) => (r.ok ? r.json() : null))
      .then((data) => {
        if (data && data.tokens) {
          langCache.set(code, data);
          return data;
        }
        return null;
      })
      .catch(() => null);
  }

  function numToWords(numStr, langData) {
    const nums = langData && langData.numbers;
    if (!nums || !Array.isArray(nums.digits) || nums.digits.length !== 10) return numStr;
    const d = nums.digits;
    const dec = nums.decimal || ".";
    if (numStr.includes(".")) {
      const [ip, fp] = numStr.split(".");
      const iw = numToWords(ip, langData);
      const fw = fp.split("").map((c) => d[Number(c)]).join(" ");
      return `${iw} ${dec} ${fw}`;
    }
    const n = Number(numStr);
    if (!Number.isFinite(n) || !Number.isInteger(n) || n < 0) return numStr;
    if (n < 10) return d[n];
    if (nums.words) {
      // Reverse lookup exact number word if available (e.g. "20" -> "twenty")
      for (const [word, val] of Object.entries(nums.words)) {
        if (val === String(n)) return word;
      }
      if (n > 20 && n < 100) {
        const tens = Math.floor(n / 10) * 10;
        const ones = n % 10;
        let tw = null;
        for (const [word, val] of Object.entries(nums.words)) {
          if (val === String(tens)) { tw = word; break; }
        }
        if (tw) return `${tw}-${d[ones]}`;
      }
    }
    return numStr.split("").map((c) => d[Number(c)]).join(" ");
  }

  function remapSource(source, langData) {
    if (!langData || !langData.tokens || langData.code === "jbo") return source;
    const entries = Object.entries(langData.tokens)
      .filter(([jbo, target]) => jbo && target)
      .map(([jbo, target]) => [jbo.toLowerCase(), target])
      .sort((a, b) => b[0].length - a[0].length);

    function matchPhrase(line, pos) {
      const rest = line.slice(pos).toLowerCase();
      for (const [from, to] of entries) {
        if (!rest.startsWith(from)) continue;
        const after = line[pos + from.length];
        if (after && /[A-Za-z0-9_']/.test(after)) continue;
        return { len: from.length, to };
      }
      return null;
    }

    return source.split("\n").map((line) => {
      let out = "";
      let i = 0;
      let inLu = false;
      while (i < line.length) {
        const ch = line[i];
        if (ch === "#") {
          out += line.slice(i);
          break;
        }
        if (ch === '"') {
          let j = i + 1;
          while (j < line.length && line[j] !== '"') {
            if (line[j] === "\\" && j + 1 < line.length) j++;
            j++;
          }
          if (j < line.length) j++;
          out += line.slice(i, j);
          i = j;
          continue;
        }
        if (ch === "." && line[i + 1] === "i" && (!line[i + 2] || !/[A-Za-z0-9_']/.test(line[i + 2]))) {
          const hit = matchPhrase(line, i);
          if (hit) {
            out += hit.to;
            i += hit.len;
            continue;
          }
        }
        if (/[0-9]/.test(ch) && (i === 0 || !/[A-Za-z0-9_]/.test(line[i - 1])) && !(ch === "0" && (line[i + 1] === "x" || line[i + 1] === "X"))) {
          let j = i;
          while (j < line.length && /[0-9]/.test(line[j])) j++;
          if (j + 1 < line.length && line[j] === "." && /[0-9]/.test(line[j + 1])) {
            j++;
            while (j < line.length && /[0-9]/.test(line[j])) j++;
          }
          const numStr = line.slice(i, j);
          out += langData.numbers ? numToWords(numStr, langData) : numStr;
          i = j;
          continue;
        }
        if (/[A-Za-z_]/.test(ch)) {
          const precededByDot = i > 0 && line[i - 1] === ".";
          const hit = precededByDot ? null : matchPhrase(line, i);
          if (inLu) {
            if (hit && line.slice(i, i + hit.len).toLowerCase() === "li'u") {
              out += hit.to;
              i += hit.len;
              inLu = false;
            } else {
              let j = i + 1;
              while (j < line.length && /[A-Za-z0-9_']/.test(line[j])) j++;
              out += line.slice(i, j);
              i = j;
            }
          } else if (hit) {
            const matchedLow = line.slice(i, i + hit.len).toLowerCase();
            out += hit.to;
            i += hit.len;
            if (matchedLow === "lu") inLu = true;
          } else {
            let j = i + 1;
            while (j < line.length && /[A-Za-z0-9_']/.test(line[j])) j++;
            out += line.slice(i, j);
            i = j;
          }
          continue;
        }
        out += ch;
        i++;
      }
      return out;
    }).join("\n");
  }

  function buildTokenSets(langData) {
    const keywords = new Set(BASE_KEYWORDS);
    const types = new Set(BASE_TYPES);
    const numWords = new Set();
    if (langData && langData.tokens) {
      for (const [jbo, target] of Object.entries(langData.tokens)) {
        const parts = String(target).toLowerCase().split(/\s+/).filter(Boolean);
        for (const t of parts) {
          if (TYPE_JBO_KEYS.has(jbo.toLowerCase())) types.add(t);
          else keywords.add(t);
        }
      }
    }
    if (langData && langData.numbers) {
      if (Array.isArray(langData.numbers.digits)) {
        langData.numbers.digits.forEach((dw) => numWords.add(String(dw).toLowerCase()));
      }
      if (langData.numbers.decimal) numWords.add(String(langData.numbers.decimal).toLowerCase());
      if (langData.numbers.negative) numWords.add(String(langData.numbers.negative).toLowerCase());
      if (langData.numbers.words) {
        Object.keys(langData.numbers.words).forEach((w) => numWords.add(w.toLowerCase()));
      }
    }
    return { keywords, types, numWords };
  }

  function highlightLine(line, keywords, types, numWords = new Set()) {
    let out = "";
    let i = 0;
    while (i < line.length) {
      const ch = line[i];

      if (ch === "#") {
        out += `<span class="jbo-comment">${esc(line.slice(i))}</span>`;
        break;
      }

      if (ch === '"') {
        let j = i + 1;
        while (j < line.length && line[j] !== '"') {
          if (line[j] === "\\" && j + 1 < line.length) j++;
          j++;
        }
        if (j < line.length) j++;
        out += `<span class="jbo-string">${esc(line.slice(i, j))}</span>`;
        i = j;
        continue;
      }

      if (ch === "." && i + 1 < line.length && /[A-Za-z_]/.test(line[i + 1])) {
        let j = i + 2;
        while (j < line.length && /[A-Za-z0-9_]/.test(line[j])) j++;
        out += `<span class="jbo-dotted">${esc(line.slice(i, j))}</span>`;
        i = j;
        continue;
      }

      if (/[0-9]/.test(ch) && (i === 0 || !/[A-Za-z0-9_]/.test(line[i - 1]))) {
        let j = i;
        if (ch === "0" && (line[i + 1] === "x" || line[i + 1] === "X")) {
          j += 2;
          while (j < line.length && /[0-9A-Fa-f]/.test(line[j])) j++;
        } else {
          while (j < line.length && /[0-9]/.test(line[j])) j++;
          if (j + 1 < line.length && line[j] === "." && /[0-9]/.test(line[j + 1])) {
            j++;
            while (j < line.length && /[0-9]/.test(line[j])) j++;
          }
        }
        out += `<span class="jbo-number">${esc(line.slice(i, j))}</span>`;
        i = j;
        continue;
      }

      if (/[A-Za-z_]/.test(ch)) {
        let j = i + 1;
        while (j < line.length && /[A-Za-z0-9_']/.test(line[j])) j++;
        const word = line.slice(i, j);
        const low = word.toLowerCase();
        if (BOOLS.has(low)) {
          out += `<span class="jbo-bool">${esc(word)}</span>`;
        } else if (numWords.has(low)) {
          out += `<span class="jbo-number">${esc(word)}</span>`;
        } else if (types.has(low)) {
          out += `<span class="jbo-type">${esc(word)}</span>`;
        } else if (keywords.has(low)) {
          out += `<span class="jbo-keyword">${esc(word)}</span>`;
        } else {
          out += esc(word);
        }
        i = j;
        continue;
      }

      const two = line.slice(i, i + 2);
      const three = line.slice(i, i + 3);
      if (["<=>", "&&=", "||=", "^^=", "**=", "//=", "<<=", ">>="].includes(three)) {
        out += `<span class="jbo-op">${esc(three)}</span>`;
        i += 3;
        continue;
      }
      if (["**", "//", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "^^", "=>", "+=", "-=", "*=", "/=", "%=", "++", "--", "!&", "!|", "!^"].includes(two)) {
        out += `<span class="jbo-op">${esc(two)}</span>`;
        i += 2;
        continue;
      }
      if ("+-*/%=!<>&|~".includes(ch)) {
        out += `<span class="jbo-op">${esc(ch)}</span>`;
        i++;
        continue;
      }

      out += esc(ch);
      i++;
    }
    return out;
  }

  function highlightHtml(text, langData) {
    const { keywords, types, numWords } = buildTokenSets(langData);
    return String(text || "").split("\n").map((l) => highlightLine(l, keywords, types, numWords)).join("\n");
  }

  function renderCodeEl(el, langData) {
    if (el.dataset.jboSource === undefined) el.dataset.jboSource = el.textContent;
    const text = remapSource(el.dataset.jboSource, langData);
    el.innerHTML = highlightHtml(text, langData);
  }

  function renderInlineCodes(langData) {
    const content = document.querySelector(".md-content");
    if (!content) return;
    content.querySelectorAll("code").forEach((el) => {
      if (el.closest("pre")) return;
      if (el.dataset.jboInlineSource === undefined) {
        el.dataset.jboInlineSource = el.textContent;
      }
      const raw = el.dataset.jboInlineSource;
      if (!langData || langData.code === "jbo") {
        el.textContent = raw;
      } else {
        el.textContent = remapSource(raw, langData);
      }
    });
  }

  function applyLanguage(code) {
    currentCode = code || "jbo";
    try { localStorage.setItem(STORAGE_KEY, currentCode); } catch (_) {}
    document.querySelectorAll(".jbo-il-select").forEach((sel) => {
      if (sel.value !== currentCode) sel.value = currentCode;
    });
    const prom = currentCode === "jbo" ? Promise.resolve(null) : loadLangJson(currentCode);
    return prom.then((langData) => {
      document.querySelectorAll(JBO_CODE_SELECTOR).forEach((el) => {
        renderCodeEl(el, langData);
      });
      renderInlineCodes(langData);
      listeners.forEach((cb) => {
        try { cb(currentCode, langData); } catch (_) {}
      });
      return langData;
    });
  }

  function getCompletions(langData) {
    const { keywords, types, numWords } = buildTokenSets(langData);
    return Array.from(new Set([...keywords, ...types, ...numWords, ...BOOLS])).sort();
  }

  window.JboIL = {
    getLanguage: () => currentCode,
    getLangData: (code) => {
      const c = code || currentCode;
      return c === "jbo" ? Promise.resolve(null) : loadLangJson(c);
    },
    getCompletions,
    remapSource,
    highlightHtml,
    applyLanguage,
    onChange: (cb) => {
      if (typeof cb === "function") listeners.add(cb);
      return () => listeners.delete(cb);
    },
  };

  function ensureGlobalDropdown(selectedCode) {
    let sel = document.getElementById("jbo-global-il-select");
    if (!sel) {
      const header = document.querySelector(".md-header__inner");
      if (!header) return;
      let wrap = header.querySelector(".jbo-global-il");
      if (!wrap) {
        wrap = document.createElement("div");
        wrap.className = "jbo-global-il";

        const label = document.createElement("label");
        label.textContent = "IL:";
        label.setAttribute("for", "jbo-global-il-select");

        sel = document.createElement("select");
        sel.id = "jbo-global-il-select";
        sel.className = "jbo-il-select";

        wrap.appendChild(label);
        wrap.appendChild(sel);

        const search = header.querySelector(".md-search");
        if (search) header.insertBefore(wrap, search);
        else header.appendChild(wrap);
      } else {
        sel = wrap.querySelector("select");
      }
    }

    if (!sel.dataset.jboIlBound) {
      sel.dataset.jboIlBound = "1";
      sel.addEventListener("change", () => applyLanguage(sel.value));
    }

    sel.innerHTML = "";
    for (const lang of langList) {
      const opt = document.createElement("option");
      opt.value = lang.code;
      opt.textContent = `${lang.name} (${lang.code})`;
      sel.appendChild(opt);
    }
    sel.value = langList.some((l) => l.code === selectedCode) ? selectedCode : "jbo";
  }

  function run() {
    let saved = "jbo";
    try { saved = localStorage.getItem(STORAGE_KEY) || "jbo"; } catch (_) {}
    currentCode = saved;

    // Immediate highlight pass in canonical Lojban (default)
    document.querySelectorAll(JBO_CODE_SELECTOR).forEach((el) => {
      renderCodeEl(el, null);
    });

    loadLangList().then(() => {
      ensureGlobalDropdown(saved);
      if (saved !== "jbo") applyLanguage(saved);
    });
  }

  if (typeof document$ !== "undefined") {
    document$.subscribe(run);
  } else if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", run);
  } else {
    run();
  }
})();
