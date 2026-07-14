#!/usr/bin/env python3
"""Generate the pui API reference (docs/site/) from README.md + src/pui/pui.h.

Sources of truth:
  - README.md "Widgets" table  -> one entry per widget (name, Flutter
    equivalent, one-line behavior)
  - src/pui/pui.h              -> the doc comment right above each
    constructor + its signature

Usage: python3 docs/generate.py
"""

import html
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "site"

CSS = """
:root { --blue: #0553b1; --ink: #202124; --line: #e0e0e0; --bg: #fff; }
@media (prefers-color-scheme: dark) {
  :root { --blue: #7cacf8; --ink: #e8eaed; --line: #3c4043; --bg: #1f1f1f; }
}
* { box-sizing: border-box; }
body { margin: 0; font: 15px/1.6 -apple-system, "Segoe UI", Roboto, sans-serif;
       color: var(--ink); background: var(--bg); }
header { background: var(--blue); color: #fff; padding: 14px 24px;
         font-size: 18px; font-weight: 600; }
header a { color: #fff; text-decoration: none; }
.wrap { display: flex; max-width: 1100px; margin: 0 auto; }
nav { width: 240px; flex-shrink: 0; border-right: 1px solid var(--line);
      padding: 16px; height: calc(100vh - 52px); overflow-y: auto;
      position: sticky; top: 0; }
nav input { width: 100%; padding: 6px 8px; margin-bottom: 12px;
            border: 1px solid var(--line); border-radius: 4px;
            background: var(--bg); color: var(--ink); }
nav a { display: block; padding: 4px 8px; color: var(--ink);
        text-decoration: none; border-radius: 4px; font-size: 14px; }
nav a:hover { background: rgba(5, 83, 177, .08); }
nav a.current { color: var(--blue); font-weight: 600; }
main { padding: 24px 32px; min-width: 0; flex: 1; }
h1 { font-size: 28px; font-weight: 500; margin: 0 0 4px; }
.equiv { color: #5f6368; margin-bottom: 20px; }
.equiv b { color: var(--blue); }
pre { background: rgba(5, 83, 177, .06); border: 1px solid var(--line);
      border-radius: 8px; padding: 14px; overflow-x: auto; font-size: 13px; }
code { font-family: "SF Mono", Menlo, Consolas, monospace; }
table { border-collapse: collapse; width: 100%; font-size: 14px; }
td, th { border-bottom: 1px solid var(--line); padding: 8px 10px;
         text-align: left; vertical-align: top; }
th { color: #5f6368; font-weight: 600; }
main a { color: var(--blue); }
.desc { max-width: 72ch; }
"""

JS = """
function filterNav(q) {
  q = q.toLowerCase();
  document.querySelectorAll('nav a[data-name]').forEach(function (a) {
    a.style.display = a.dataset.name.includes(q) ? '' : 'none';
  });
}
"""


def parse_readme_table():
    text = (ROOT / "README.md").read_text()
    entries = []
    for line in text.splitlines():
        m = re.match(r"\|\s*`(pui_\w+)\(.*?`\s*\|\s*(.+?)\s*\|\s*(.+?)\s*\|$", line)
        if m:
            entries.append({
                "name": m.group(1),
                "flutter": re.sub(r"`", "", m.group(2)),
                "summary": m.group(3),
            })
    return entries


def parse_header():
    """Map constructor name -> (doc comment, signature) from pui.h."""
    text = (ROOT / "src" / "pui" / "pui.h").read_text()
    docs = {}
    comment: list[str] = []
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("//"):
            comment.append(stripped[2:].strip())
            continue
        m = re.match(r"(PuiWidget\*|float|int|void)\s+(pui_\w+)\((.*)\);", stripped)
        if m:
            docs[m.group(2)] = {
                "doc": " ".join(comment).strip(),
                "sig": stripped.rstrip(";"),
            }
        if stripped and not stripped.startswith("//"):
            comment = []
    return docs


def md_inline(s):
    s = html.escape(s)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    return s


def page(title, nav_html, body):
    return f"""<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)} - pui API</title><style>{CSS}</style><script>{JS}</script></head>
<body><header><a href="index.html">pui</a> &nbsp;&middot;&nbsp; Playdate UI toolkit API reference</header>
<div class="wrap"><nav><input placeholder="Filter widgets..." oninput="filterNav(this.value)">{nav_html}</nav>
<main>{body}</main></div></body></html>"""


def main():
    entries = parse_readme_table()
    header_docs = parse_header()
    OUT.mkdir(parents=True, exist_ok=True)

    def nav(current=None):
        links = [f'<a href="index.html">Overview</a>']
        for e in sorted(entries, key=lambda e: e["name"]):
            cls = ' class="current"' if e["name"] == current else ""
            links.append(
                f'<a href="{e["name"]}.html" data-name="{e["name"]}"{cls}>{e["name"]}</a>')
        return "\n".join(links)

    # Index: overview + full table.
    rows = "".join(
        f'<tr><td><a href="{e["name"]}.html"><code>{e["name"]}</code></a></td>'
        f'<td>{md_inline(e["flutter"])}</td><td class="desc">{md_inline(e["summary"])}</td></tr>'
        for e in entries)
    body = (f"<h1>pui &mdash; widget index</h1>"
            f'<p class="equiv">Flutter-style declarative UI for the Playdate, in C. '
            f"{len(entries)} widgets. Layout: constraints down, sizes up; the tree is "
            f"rebuilt from a bump arena every frame.</p>"
            f"<table><tr><th>Widget</th><th>Flutter equivalent</th><th>Behavior</th></tr>{rows}</table>")
    (OUT / "index.html").write_text(page("Widget index", nav(), body))

    # Per-widget pages.
    for e in entries:
        hd = header_docs.get(e["name"], {})
        sig = hd.get("sig", "")
        doc = hd.get("doc", "")
        body = (f"<h1><code>{e['name']}</code></h1>"
                f'<p class="equiv">Flutter equivalent: <b>{md_inline(e["flutter"])}</b></p>')
        if sig:
            body += f"<pre><code>{html.escape(sig)};</code></pre>"
        body += f'<p class="desc">{md_inline(e["summary"])}</p>'
        if doc:
            body += f"<h3>Header notes</h3><p class='desc'>{md_inline(doc)}</p>"
        body += '<p><a href="index.html">&larr; all widgets</a></p>'
        (OUT / f"{e['name']}.html").write_text(page(e["name"], nav(e["name"]), body))

    print(f"generated {len(entries) + 1} pages in {OUT}")


if __name__ == "__main__":
    main()
