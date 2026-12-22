"""Build the plain HTML/CSS/JS Single-Page Application (SPA) wiki into wiki/.

Replaces MkDocs Material runtime with:
  - wiki/index.html        (plain HTML SPA shell with persistent Alpine VM dock)
  - wiki/spa/spa.{css,js}  (layout CSS & hash-based router preventing full reloads)
  - wiki/themes/*.{css,html} + index.json (standalone theme files)
  - wiki/assets/*          (highlighter, playground, VFS, shell, VM, WASM)
  - wiki/lang/*            (Input Language JSON maps + index.json)
  - wiki/pages/*.html      (pre-rendered HTML fragments + manifest.json)
"""
import html
import json
import re
import shutil
import sys
from pathlib import Path

try:
    import markdown as md_lib
except ImportError:
    md_lib = None

WIKI_SRC = Path("_wiki")
OUT_DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("wiki")
ASSETS_SRC = Path("docs/assets")
SPA_SRC = Path("docs/spa")
THEMES_SRC = Path("docs/themes")
LANG_SRC = Path("lang")

NAV_ORDER = [
    ("Language-Specification", "Overview & Limits"),
    ("Basic-Syntax-and-Natural-Fragment", "Basic Syntax & Natural"),
    ("Boolean-Logic-and-Testing", "Boolean Logic & Testing"),
    ("Lexical-Scopes", "Lexical Scopes"),
    ("Math-and-Expressions", "Math & Expressions"),
    ("Functions-and-Operator-Overloading", "Functions & Overloading"),
    ("Control-Flow", "Control Flow"),
    ("Types-and-Structs", "Types & Structs"),
    ("Packages", "Packages"),
    ("Collections", "Collections"),
    ("Hardware-and-Embedded-Built-ins", "Hardware Built-ins"),
    ("Input-Languages", "Input Languages"),
    ("Targets-and-CLI-Reference", "Targets & CLI"),
    ("language", "Language Reference"),
]


def rewrite_links_to_spa(text: str, is_example: bool, known_pages: set[str], example_names: set[str]) -> str:
    def repl(m):
        label, raw_target = m.group(1), m.group(2).strip()
        if raw_target.startswith(("http://", "https://", "mailto:", "#")):
            return m.group(0)
        base = raw_target.split("#", 1)[0]
        stem = base[:-3] if base.endswith(".md") else base
        stem = stem.strip("/")
        if stem in ("Home", "index"):
            return f"[{label}](#/index)"
        if stem.startswith("Example-"):
            ex = stem[8:]
            if ex in example_names:
                return f"[{label}](#/examples/{ex})"
        if stem.startswith("examples/"):
            return f"[{label}](#/{stem})"
        if stem in known_pages:
            return f"[{label}](#/{stem})"
        return m.group(0)

    parts = re.split(r"(```.*?```)", text, flags=re.S)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", repl, parts[i])
    return "".join(parts)


def upgrade_jbo_fences(text: str, is_example_page: bool) -> str:
    def render_jbo_html(body: str) -> str:
        if body.endswith("\n"):
            body = body[:-1]
        return f'\n<div class="language-jbo highlight"><pre class="jbo"><code class="language-jbo">{html.escape(body)}</code></pre></div>\n'

    if is_example_page:
        text = re.sub(
            r"(## Source \(`[^`]+\.jbo`\)\s*\n+)```(?:jbo|text)\n(.*?)```",
            lambda m: m.group(1) + render_jbo_html(m.group(2)),
            text,
            flags=re.S,
        )

    def repl_fence(m):
        lang, body = m.group(1), m.group(2)
        if lang == "jbo" or re.search(
            r"\b(fancu|stura|pamei|girzu|pilno|ganai|cabna|cnino|fanmo|xruti|gasnu|cusku|function|struct|package|returns|end function|end struct)\b",
            body,
        ):
            return render_jbo_html(body)
        return m.group(0)

    return re.sub(r"```(jbo|text)\n(.*?)```", repl_fence, text, flags=re.S)


def render_markdown(md_text: str) -> str:
    if md_lib is not None:
        return md_lib.markdown(md_text, extensions=["fenced_code", "tables", "toc", "sane_lists"])
    # Minimal stdlib fallback when python-markdown is absent
    out = []
    in_code = False
    code_buf = []
    for line in md_text.splitlines():
        if line.startswith("```"):
            if in_code:
                out.append(f"<pre><code>{html.escape(chr(10).join(code_buf))}</code></pre>")
                code_buf = []
                in_code = False
            else:
                in_code = True
            continue
        if in_code:
            code_buf.append(line)
            continue
        if line.lstrip().startswith("<div class=\"language-jbo"):
            out.append(line)
            continue
        m = re.match(r"^(#{1,4})\s+(.*)$", line)
        if m:
            lvl = len(m.group(1))
            out.append(f"<h{lvl}>{inline_md(m.group(2))}</h{lvl}>")
        elif line.strip() == "":
            continue
        else:
            out.append(f"<p>{inline_md(line)}</p>")
    return "\n".join(out)


def inline_md(s: str) -> str:
    s = html.escape(s)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", s)
    s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', s)
    return s


def extract_title(md_text: str, fallback: str) -> str:
    for line in md_text.splitlines():
        m = re.match(r"^#\s+(.+)$", line.strip())
        if m:
            return re.sub(r"`", "", m.group(1)).strip()
    return fallback


def strip_html(text: str) -> str:
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", " ", text)).strip()[:400]


def main():
    if OUT_DIR.exists():
        shutil.rmtree(OUT_DIR)
    OUT_DIR.mkdir(parents=True)
    pages_dir = OUT_DIR / "pages"
    (pages_dir / "examples").mkdir(parents=True, exist_ok=True)

    # 1. Copy SPA shell, themes, assets, and lang files
    shutil.copy2(SPA_SRC / "index.html", OUT_DIR / "index.html")
    shutil.copytree(SPA_SRC, OUT_DIR / "spa", ignore=shutil.ignore_patterns("index.html"))
    shutil.copytree(THEMES_SRC, OUT_DIR / "themes")
    shutil.copytree(ASSETS_SRC, OUT_DIR / "assets")

    if LANG_SRC.exists():
        lang_out = OUT_DIR / "lang"
        lang_out.mkdir(parents=True, exist_ok=True)
        index_entries = []
        for jf in sorted(LANG_SRC.glob("*.json")):
            if jf.name == "index.json":
                continue
            shutil.copy2(jf, lang_out / jf.name)
            try:
                meta = json.loads(jf.read_text(encoding="utf-8"))
                index_entries.append({
                    "code": meta.get("code", jf.stem),
                    "name": meta.get("name", jf.stem),
                    "file": jf.name,
                })
            except Exception:
                continue
        index_entries.sort(key=lambda e: (0 if e["code"] == "jbo" else 1, e["code"]))
        (lang_out / "index.json").write_text(json.dumps(index_entries, indent=2) + "\n", encoding="utf-8")

    # 2. Collect wiki markdown sources
    wiki_mds = sorted(WIKI_SRC.rglob("*.md")) if WIKI_SRC.exists() else []
    known_pages = set()
    example_names = set()
    for p in wiki_mds:
        if p.stem in ("_Sidebar", "_Footer"):
            continue
        if p.stem.startswith("Example-"):
            example_names.add(p.stem[8:])
        else:
            known_pages.add(p.stem)
    if Path("docs/language.md").exists():
        known_pages.add("language")

    pages_meta = []
    page_by_slug = {}

    def emit_page(slug: str, raw_md: str, is_example: bool, fallback_title: str):
        title = extract_title(raw_md, fallback_title)
        rewritten = rewrite_links_to_spa(raw_md, is_example, known_pages, example_names)
        upgraded = upgrade_jbo_fences(rewritten, is_example)
        frag = render_markdown(upgraded)
        out_file = pages_dir / f"{slug}.html"
        out_file.parent.mkdir(parents=True, exist_ok=True)
        out_file.write_text(frag + "\n", encoding="utf-8")
        entry = {"slug": slug, "title": title, "search": strip_html(frag)}
        pages_meta.append(entry)
        page_by_slug[slug] = entry

    for p in wiki_mds:
        if p.stem in ("_Sidebar", "_Footer"):
            continue
        raw = p.read_text(encoding="utf-8")
        if p.stem.startswith("Example-"):
            ex = p.stem[8:]
            emit_page(f"examples/{ex}", raw, True, ex)
        elif p.stem == "Home":
            emit_page("index", raw, False, "Home")
        else:
            emit_page(p.stem, raw, False, p.stem.replace("-", " "))

    if Path("docs/language.md").exists():
        emit_page("language", Path("docs/language.md").read_text(encoding="utf-8"), False, "Language Reference")

    # Fallback index page if _wiki/ wasn't checked out (e.g. local smoke builds)
    if "index" not in page_by_slug:
        readme_md = Path("README.md").read_text(encoding="utf-8") if Path("README.md").exists() else "# jbocc\n"
        emit_page("index", readme_md, False, "Home")

    # 3. Build grouped SPA navigation
    nav_groups = [
        {"title": "jbocc", "items": [{"slug": "index", "title": "Home", "search": page_by_slug["index"]["search"]}]}
    ]

    spec_items = []
    seen = {"index"}
    for slug, label in NAV_ORDER:
        if slug in page_by_slug:
            spec_items.append({"slug": slug, "title": label, "search": page_by_slug[slug]["search"]})
            seen.add(slug)
    for slug, entry in sorted(page_by_slug.items()):
        if slug not in seen and not slug.startswith("examples/") and slug != "Examples":
            spec_items.append({"slug": slug, "title": entry["title"], "search": entry["search"]})
    if spec_items:
        nav_groups.append({"title": "Language Specification", "items": spec_items})

    ex_items = []
    if "Examples" in page_by_slug:
        ex_items.append({"slug": "Examples", "title": "All Examples", "search": page_by_slug["Examples"]["search"]})
    for ex in sorted(example_names):
        slug = f"examples/{ex}"
        if slug in page_by_slug:
            ex_items.append({"slug": slug, "title": ex, "search": page_by_slug[slug]["search"]})
    if ex_items:
        nav_groups.append({"title": "Examples", "items": ex_items})

    manifest = {"pages": pages_meta, "nav": nav_groups}
    (pages_dir / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Built plain HTML/CSS/JS SPA in {OUT_DIR}/ ({len(pages_meta)} pages, {len(example_names)} examples)")


if __name__ == "__main__":
    main()
