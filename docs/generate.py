#!/usr/bin/env python3
"""Generate docs/site/ and the README widget table from src/pdui/pdui.h.

Usage: python3 docs/generate.py
"""

import html
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "site"

# BEM names; lengths in rem on the browser's 16 px base.
CSS = """
:root { --blue: #0553b1; --ink: #202124; --muted: #5f6368; --line: #e0e0e0;
        --bg: #fff; --code-bg: rgba(5, 83, 177, .06); }
@media (prefers-color-scheme: dark) {
  :root { --blue: #7cacf8; --ink: #e8eaed; --muted: #9aa0a6; --line: #3c4043; --bg: #1f1f1f; }
}
.page { box-sizing: border-box; margin: 0; color: var(--ink); background: var(--bg);
        font: 1rem/1.5 -apple-system, "Segoe UI", Roboto, sans-serif; }
.header { padding: 1rem 1.5rem; background: #0553b1; color: #fff;
          font-size: 1.125rem; font-weight: 600; }
.header__link { color: inherit; text-decoration: none; }
.layout { display: flex; max-width: 74rem; margin: 0 auto; }
.layout__main { flex: 1; min-width: 0; padding: 1.5rem 2rem; }
.nav { box-sizing: border-box; position: sticky; top: 0; flex-shrink: 0;
       width: 15rem; height: 100vh; padding: 1rem; overflow-y: auto;
       border-right: 0.0625rem solid var(--line); }
.nav__filter { box-sizing: border-box; width: 100%; margin-bottom: 0.75rem;
               padding: 0.375rem 0.5rem; border: 0.0625rem solid var(--line);
               border-radius: 0.25rem; background: var(--bg); color: var(--ink);
               font: inherit; font-size: 0.875rem; }
.nav__link { display: block; padding: 0.25rem 0.5rem; border-radius: 0.25rem;
             color: var(--ink); font-size: 0.875rem; text-decoration: none; }
.nav__link:hover { background: var(--code-bg); }
.nav__link--current { color: var(--blue); font-weight: 600; }
.nav__link--hidden { display: none; }
.title { margin: 0 0 0.25rem; font-size: 1.75rem; font-weight: 500; overflow-wrap: anywhere; }
.subtitle { margin: 2rem 0 0.75rem; font-size: 1.375rem; }
.text { max-width: 72ch; }
.equivalent { margin: 0 0 1.25rem; color: var(--muted); }
.equivalent__name { color: var(--blue); }
.code { font-family: "SF Mono", Menlo, Consolas, monospace; }
.signature { margin: 1.25rem 0; padding: 0.875rem; overflow-x: auto;
             border: 0.0625rem solid var(--line); border-radius: 0.5rem;
             background: var(--code-bg); font-size: 0.8125rem; }
.catalog { display: grid; gap: 1.25rem;
           grid-template-columns: repeat(auto-fill, minmax(min(100%, 25.125rem), 1fr)); }
.card { color: var(--ink); text-decoration: none; }
.card__name { display: block; margin-top: 0.5rem; color: var(--blue); overflow-wrap: anywhere; }
.card__equivalent { color: var(--muted); font-size: 0.875rem; }
/* The size comes from the img attributes, a whole multiple of the capture's
   400 x 240: any other scale drops lines from 1-bit art. */
.shot { display: block; max-width: calc(100% - 0.125rem); height: auto;
        border: 0.0625rem solid var(--line); border-radius: 0.375rem;
        background: #fff; image-rendering: pixelated; }
.shot--missing { display: grid; place-items: center; max-width: 25rem;
                 aspect-ratio: 5 / 3; background: none; color: var(--muted); }
.card:hover .shot, .card:focus-visible .shot { border-color: var(--blue); }
@media (max-width: 74rem) { .shot--large { image-rendering: auto; } }
@media (max-width: 47.5rem) {
  .nav { display: none; }
  .layout__main { padding: 1.25rem 1rem; }
}
@media (max-width: 28rem) { .shot { image-rendering: auto; } }
"""

JS = """
function filterNav(q) {
  q = q.toLowerCase();
  document.querySelectorAll('.nav__link[data-name]').forEach(function (a) {
    a.classList.toggle('nav__link--hidden', !a.dataset.name.includes(q));
  });
}
"""


def parse_header():
    """Returns [(section title, [widget])] from pdui.h, in file order.

    A widget is a constructor whose comment starts with its Flutter name in
    [brackets].
    """
    text = (ROOT / "src" / "pdui" / "pdui.h").read_text()
    rule = r"// -{70,}\n"
    sections = []
    parts = re.split(rule + r"// (.+)\n(?://.*\n)*?" + rule, text)
    for title, body in zip(parts[1::2], parts[2::2]):
        widgets = []
        for m in re.finditer(r"((?://.*\n)+)(PduiWidget\* (pdui_\w+)\([^;]*\);)", body):
            doc = " ".join(line[2:].strip() for line in m.group(1).splitlines())
            tag = re.match(r"\[(.+?)\] (.+)", doc)
            if tag is None:
                raise SystemExit(f"{m.group(3)}: its comment must start with [Flutter name]")
            widgets.append({
                "name": m.group(3),
                "flutter": "" if tag.group(1) == "none" else tag.group(1),
                "doc": tag.group(2),
                "summary": re.match(r".+?[.](?= |$)", tag.group(2)).group(0),
                "sig": m.group(2),
            })
        if widgets:
            sections.append((title, widgets))
    return sections


def readme_table(sections):
    lines = []
    for title, widgets in sections:
        lines += [f"### {title}", "", "| Widget | Flutter | |", "| --- | --- | --- |"]
        lines += [f"| `{w['name']}` | {w['flutter'] or '–'} | {w['summary']} |" for w in widgets]
        lines.append("")
    return "\n".join(lines)


def write_readme(sections):
    path = ROOT / "README.md"
    begin, end = "<!-- widgets: generated by docs/generate.py -->\n", "<!-- /widgets -->"
    head, rest = path.read_text().split(begin)
    tail = rest.split(end)[1]
    path.write_text(f"{head}{begin}\n{readme_table(sections)}\n{end}{tail}")


def md_inline(s):
    s = html.escape(s)
    s = re.sub(r"`([^`]+)`", r'<code class="code">\1</code>', s)
    return s


def shot(name, scale=1):
    """The capture from docs/capture.py: a GIF with a still for reduced motion."""
    png, gif = (OUT / "img" / f"{name}{ext}" for ext in (".png", ".gif"))
    if not png.exists():
        return '<span class="shot shot--missing">no capture</span>'
    img = (f'<img class="shot{" shot--large" if scale > 1 else ""}" '
           f'src="img/{(gif if gif.exists() else png).name}" alt="{name} on a Playdate" '
           f'width="{400 * scale}" height="{240 * scale}" loading="lazy">')
    if not gif.exists():
        return img
    return ('<picture><source media="(prefers-reduced-motion: reduce)" '
            f'srcset="img/{png.name}">{img}</picture>')


def page(title, nav_html, body):
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)} - pdui</title><style>{CSS}</style><script>{JS}</script></head>
<body class="page"><header class="header"><a class="header__link" href="index.html">pdui</a> &middot; Playdate UI toolkit</header>
<div class="layout"><nav class="nav"><input class="nav__filter" aria-label="Filter widgets" placeholder="Filter widgets..." oninput="filterNav(this.value)">{nav_html}</nav>
<main class="layout__main">{body}</main></div></body></html>"""


def main():
    sections = parse_header()
    widgets = [w for _, group in sections for w in group]
    write_readme(sections)
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.html"):
        old.unlink()

    def nav(current=None):
        links = ['<a class="nav__link" href="index.html">Overview</a>']
        for name in sorted(w["name"] for w in widgets):
            mark = ' nav__link--current" aria-current="page' if name == current else ""
            links.append(f'<a class="nav__link{mark}" href="{name}.html" data-name="{name}">{name}</a>')
        return "\n".join(links)

    body = ('<h1 class="title">pdui widgets</h1>'
            '<p class="text">Flutter-style widgets in C for the Playdate. '
            'Every picture was captured on a real console.</p>')
    for title, group in sections:
        cards = "".join(
            f'<a class="card" href="{w["name"]}.html">{shot(w["name"])}'
            f'<code class="code card__name">{w["name"]}</code>'
            f'<span class="card__equivalent">{html.escape(w["flutter"])}</span></a>'
            for w in group)
        body += (f'<h2 class="subtitle">{html.escape(title)}</h2>'
                 f'<div class="catalog">{cards}</div>')
    (OUT / "index.html").write_text(page("Widgets", nav(), body))

    for w in widgets:
        equiv = (f'<p class="equivalent">Flutter: <b class="equivalent__name">'
                 f'{html.escape(w["flutter"])}</b></p>') if w["flutter"] else ""
        body = (f'<h1 class="title code">{w["name"]}</h1>{equiv}{shot(w["name"], scale=2)}'
                f'<pre class="code signature">{html.escape(w["sig"])}</pre>'
                f'<p class="text">{md_inline(w["doc"])}</p>')
        (OUT / f"{w['name']}.html").write_text(page(w["name"], nav(w["name"]), body))

    print(f"generated {len(widgets) + 1} pages in {OUT}, and the README table")


if __name__ == "__main__":
    main()
