(function () {
  const KEYWORDS = new Set([
    // Lojban
    "fancu", "gasnu", "fanmo", "xruti", "ganai", "gi", "cabna", "ro", "vi",
    "rapli", "stura", "pamei", "cnino", "vasru", "liste", "porsi", "mapti",
    "jmina", "klani", "girzu", "pilno", "pe", "fi", "du", "jalge", "sevzi",
    "tu'e", "tu'u", "cusku", "lu", "li'u", "xu", "ma", "mi", "do", "ti", "ta",
    "tu", "prami", "pendo", "nelci", "citka", "na", "je", "ja", "se", "te",
    "ve", "xe", "be", "be'o", "ja'a", "je'a", "na'e", "no'e", "to'e", "test", "math",
    // English (-il en)
    "function", "func", "does", "end", "return", "returns", "if", "then",
    "while", "for", "in", "loop", "struct", "operator", "new", "contains",
    "size", "array", "list", "map", "append", "len", "package", "use", "of",
    "on", "to", "is", "self", "print", "say", "nothing", "void"
  ]);

  const TYPES = new Set([
    "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64",
    "f32", "f64", "namcu", "jetnu", "lerfu", "noda",
    "bool", "num", "str", "string", "int", "uint", "float", "double"
  ]);

  const BOOLS = new Set(["true", "false", "yes", "no", "go'i", "jitfa"]);

  function esc(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  function highlightLine(line) {
    let out = "";
    let i = 0;
    while (i < line.length) {
      const ch = line[i];

      // Comment to end of line
      if (ch === "#") {
        out += `<span class="jbo-comment">${esc(line.slice(i))}</span>`;
        break;
      }

      // Double-quoted string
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

      // Dotted identifier (.foo, .area, .lerfu)
      if (ch === "." && i + 1 < line.length && /[A-Za-z_]/.test(line[i + 1])) {
        let j = i + 2;
        while (j < line.length && /[A-Za-z0-9_]/.test(line[j])) j++;
        out += `<span class="jbo-dotted">${esc(line.slice(i, j))}</span>`;
        i = j;
        continue;
      }

      // Numbers (hex or decimal/float)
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

      // Words / keywords (supporting Lojban apostrophe inside words like tu'e, li'u, go'i)
      if (/[A-Za-z_]/.test(ch)) {
        let j = i + 1;
        while (j < line.length && /[A-Za-z0-9_']/.test(line[j])) j++;
        const word = line.slice(i, j);
        const low = word.toLowerCase();
        if (BOOLS.has(low)) {
          out += `<span class="jbo-bool">${esc(word)}</span>`;
        } else if (TYPES.has(low)) {
          out += `<span class="jbo-type">${esc(word)}</span>`;
        } else if (KEYWORDS.has(low)) {
          out += `<span class="jbo-keyword">${esc(word)}</span>`;
        } else {
          out += esc(word);
        }
        i = j;
        continue;
      }

      // Operators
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

  function run() {
    document.querySelectorAll("code.language-jbo, pre.jbo code").forEach((el) => {
      if (el.dataset.jboHighlighted) return;
      el.dataset.jboHighlighted = "1";
      const lines = el.textContent.split("\n");
      el.innerHTML = lines.map(highlightLine).join("\n");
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
