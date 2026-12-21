"""Prepare docs_build/ from _wiki/ and docs/ for MkDocs.

- Places Example-<name>.md at docs_build/examples/<name>.md so MkDocs writes
  each example's HTML to examples/<name>/index.html inside the example directory.
- Rewrites GitHub Wiki extensionless links to valid MkDocs relative paths.
- Upgrades ```text blocks for .jbo sources to ```jbo for syntax highlighting.
"""
import html
import json
import re
import shutil
from pathlib import Path

WIKI_SRC = Path("_wiki")
DOCS_OUT = Path("docs_build")
ASSETS_SRC = Path("docs/assets")
LANG_SRC = Path("lang")


def rewrite_links(text: str, is_example_page: bool, known_pages: set[str], example_names: set[str]) -> str:
    # Use clean .md targets so MkDocs resolves directory URLs (Page/index.html) at any depth.
    def repl(m):
        label, raw_target = m.group(1), m.group(2).strip()
        if raw_target.startswith(("http://", "https://", "mailto:", "#")):
            return m.group(0)
        if "#" in raw_target:
            base, anchor = raw_target.split("#", 1)
            anchor = "#" + anchor
        else:
            base, anchor = raw_target, ""
        stem = base[:-3] if base.endswith(".md") else base
        if stem == "Home":
            target = "../index.md" if is_example_page else "index.md"
            return f"[{label}]({target}{anchor})"
        if stem.startswith("Example-"):
            ex = stem[8:]
            if ex in example_names:
                target = f"{ex}.md" if is_example_page else f"examples/{ex}.md"
                return f"[{label}]({target}{anchor})"
        if stem in known_pages:
            target = f"../{stem}.md" if is_example_page else f"{stem}.md"
            return f"[{label}]({target}{anchor})"
        return m.group(0)

    # Rewrite markdown links outside fenced code blocks
    parts = re.split(r"(```.*?```)", text, flags=re.S)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", repl, parts[i])
    return "".join(parts)


def upgrade_jbo_fences(text: str, is_example_page: bool) -> str:
    def render_jbo_html(body: str) -> str:
        # Strip a single trailing newline inside fenced code block
        if body.endswith("\n"):
            body = body[:-1]
        return f'\n<div class="language-jbo highlight"><pre class="jbo"><code class="language-jbo">{html.escape(body)}</code></pre></div>\n'

    if is_example_page:
        # Turn ```jbo or ```text blocks directly following "## Source (`*.jbo`)" into highlighted <pre class="jbo">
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


def main():
    if DOCS_OUT.exists():
        shutil.rmtree(DOCS_OUT)
    DOCS_OUT.mkdir(parents=True)
    (DOCS_OUT / "examples").mkdir(parents=True)

    if ASSETS_SRC.exists():
        shutil.copytree(ASSETS_SRC, DOCS_OUT / "assets")

    # Copy all Input Language (IL) JSON files and emit lang/index.json for the dropdown
    if LANG_SRC.exists():
        lang_out = DOCS_OUT / "lang"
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
        # Ensure Lojban (jbo) appears first in the dropdown
        index_entries.sort(key=lambda e: (0 if e["code"] == "jbo" else 1, e["code"]))
        (lang_out / "index.json").write_text(json.dumps(index_entries, indent=2) + "\n", encoding="utf-8")

    wiki_mds = sorted(WIKI_SRC.rglob("*.md"))
    known_pages = set()
    example_names = set()
    for p in wiki_mds:
        if p.stem in ("_Sidebar", "_Footer"):
            continue
        if p.stem.startswith("Example-"):
            example_names.add(p.stem[8:])
        else:
            known_pages.add(p.stem)
    known_pages.add("language")

    for p in wiki_mds:
        if p.stem in ("_Sidebar", "_Footer"):
            continue
        raw = p.read_text(encoding="utf-8")
        if p.stem.startswith("Example-"):
            ex = p.stem[8:]
            content = rewrite_links(raw, True, known_pages, example_names)
            content = upgrade_jbo_fences(content, True)
            out_path = DOCS_OUT / "examples" / f"{ex}.md"
            out_path.write_text(content, encoding="utf-8")
        else:
            content = rewrite_links(raw, False, known_pages, example_names)
            content = upgrade_jbo_fences(content, False)
            out_path = DOCS_OUT / ("index.md" if p.stem == "Home" else p.name)
            out_path.write_text(content, encoding="utf-8")

    lang_md = Path("docs/language.md")
    if lang_md.exists():
        raw = lang_md.read_text(encoding="utf-8")
        (DOCS_OUT / "language.md").write_text(upgrade_jbo_fences(raw, False), encoding="utf-8")

    print(f"Prepared {len(known_pages)} core pages and {len(example_names)} example pages in {DOCS_OUT}/")


if __name__ == "__main__":
    main()
