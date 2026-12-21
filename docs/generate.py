#!/usr/bin/env python3
"""Generate docs/site/ and the README widget table from src/pdui/pdui.h.

Usage: python3 docs/generate.py
"""

import html
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "site"

# BEM names; lengths in rem on the browser's 16 px base. The colors are the ones
# in play.date's stylesheet. The font is Allo 1.2.5, https://allo.joshpuckett.me.
CSS = """
@font-face { font-family: Allo; src: url(font/AlloVariableFriendly.woff2) format("woff2");
             font-weight: 100 900; font-display: swap; }
:root { --yellow: #ffc833; --device: #fbc651; --black: #1d1c18; --accent: #6c00ff;
        --ink: #1d1c18; --muted: #57554e; --line: #bbb; --bg: #fff; --panel: #efefef; }
@media (prefers-color-scheme: dark) {
  :root { --accent: #ffc833; --ink: #f5f5f5; --muted: #b1afa8; --line: #57554e;
          --bg: #1d1c18; --panel: #312f28; }
}
.page { box-sizing: border-box; margin: 0; color: var(--ink); background: var(--bg);
        font: 1rem/1.5 Allo, Helvetica, Arial, sans-serif; }
.header { padding: 1rem 1.5rem; background: var(--yellow); color: var(--black); }
.header__link { color: inherit; font-size: 1.75rem; font-weight: 800; line-height: 1.2;
                letter-spacing: -0.03em; text-decoration: none; }
.header__version { margin-left: 0.25rem; font-size: 0.875rem; font-weight: 600; }
.layout { display: flex; max-width: 75rem; margin: 0 auto; }
.layout__main { flex: 1; min-width: 0; padding: 1.5rem 2rem; }
.nav { box-sizing: border-box; position: sticky; top: 0; flex-shrink: 0;
       width: 15rem; height: 100vh; padding: 1rem; overflow-y: auto; }
.nav__filter { box-sizing: border-box; width: 100%; margin-bottom: 0.75rem;
               padding: 0.5rem 0.875rem; border: 0.125rem solid var(--ink);
               border-radius: 1.25rem; background: var(--bg); color: var(--ink);
               font: inherit; font-size: 0.875rem; }
.nav__link { display: block; padding: 0.25rem 0.875rem; border-radius: 1rem;
             color: var(--ink); font-size: 0.875rem; text-decoration: none; }
.nav__link:hover { background: var(--panel); }
.nav__link--current, .nav__link--current:hover { background: var(--yellow);
                                                 color: var(--black); font-weight: 700; }
.nav__group { margin-top: 1rem; }
.nav__heading { margin-bottom: 0.25rem; padding: 0.25rem 0.875rem; border-radius: 1rem;
                font-size: 0.875rem; font-weight: 800; cursor: pointer; }
.nav__heading:hover { background: var(--panel); }
.nav__link--hidden { display: none; }
.title { margin: 0 0 0.25rem; font-size: 2.25rem; font-weight: 800; line-height: 1.2;
         letter-spacing: -0.02em; overflow-wrap: anywhere; }
.subtitle { margin: 2.25rem 0 0.75rem; font-size: 1.5rem; font-weight: 800; }
.text { max-width: 72ch; }
.text__link { color: var(--accent); }
.equivalent { margin: 0 0 1.25rem; color: var(--muted); }
.equivalent__name { color: var(--accent); }
.code { font-family: "SF Mono", Menlo, Consolas, monospace;
        font-variant-ligatures: none; }
.listing { margin: 1.25rem 0; padding: 1rem; overflow-x: auto; border-radius: 0.75rem;
           background: var(--panel); font-size: 0.8125rem; line-height: 1.6; }
.listing--sample { background: #312f28; color: #f5f5f5; }
.helpers__toggle { color: var(--accent); font-weight: 600; cursor: pointer; }
.catalog { display: grid; gap: 1.5rem 1.25rem;
           grid-template-columns: repeat(auto-fill, minmax(min(100%, 26rem), 1fr)); }
.card { color: var(--ink); text-decoration: none; }
.card__name { display: block; margin-top: 0.5rem; color: var(--accent); font-weight: 700;
              overflow-wrap: anywhere; }
.card__text { margin: 0.25rem 0 0.75rem; font-size: 0.875rem; }
.player { display: block; width: 100%; margin-top: 0.75rem; max-width: 26rem; }
.card__equivalent { color: var(--muted); font-size: 0.875rem; }
/* The size comes from the img attributes, a whole multiple of the capture's
   400 x 240: any other scale drops lines from 1-bit art. */
.shot { display: block; max-width: calc(100% - 1rem); height: auto;
        border: 0.5rem solid var(--device); border-radius: 0.875rem;
        background: #fff; image-rendering: pixelated; }
.shot--missing { display: grid; place-items: center; max-width: 25rem;
                 aspect-ratio: 5 / 3; background: #312f28; color: #b1afa8; }
.card:hover .shot, .card:focus-visible .shot { border-color: var(--accent); }
.footer { padding: 1.5rem; color: var(--muted); font-size: 0.875rem; text-align: center; }
@media (max-width: 75rem) { .shot--large { image-rendering: auto; } }
@media (max-width: 47.5rem) {
  .nav { display: none; }
  .layout__main { padding: 1.25rem 1rem; }
}
@media (max-width: 29rem) { .shot { image-rendering: auto; } }
"""

JS = """
function filterNav(q) {
  q = q.toLowerCase();
  document.querySelectorAll('.nav__link[data-name]').forEach(function (a) {
    a.classList.toggle('nav__link--hidden', !a.dataset.name.includes(q));
  });
  q ? navGroups(function (g) { g.open = true; }) : restoreNav();
}
function navGroups(fn) { document.querySelectorAll('.nav__group').forEach(fn); }
// Closed groups stay closed on the next page. Storage can be off in the browser.
function restoreNav() {
  navGroups(function (g) {
    try { g.open = localStorage.getItem('nav-' + g.dataset.group) !== 'closed'; } catch (e) {}
  });
}
function saveNav(heading) {
  var g = heading.parentElement; // still in the state before the click
  try { localStorage.setItem('nav-' + g.dataset.group, g.open ? 'closed' : 'open'); } catch (e) {}
}
"""


def parse_header():
    """Returns [(section title, [widget])] from pdui.h, in file order.

    A widget is a constructor whose comment starts with its Flutter name in
    [brackets]. Other functions are included when theirs does too.
    """
    text = (ROOT / "src" / "pdui" / "pdui.h").read_text()
    rule = r"// -{70,}\n"
    sections = []
    parts = re.split(rule + r"// (.+)\n(?://.*\n)*?" + rule, text)
    for title, body in zip(parts[1::2], parts[2::2]):
        widgets = []
        for m in re.finditer(r"((?://.*\n)+)((?:PduiWidget\* |void )(pdui_\w+)\([^;]*\);)", body):
            doc = " ".join(line[2:].strip() for line in m.group(1).splitlines())
            tag = re.match(r"\[(.+?)\] (.+)", doc)

            if tag is None and not m.group(2).startswith("PduiWidget"):
                continue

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


def parse_sounds():
    """The functions in the Sound section of pdui.h, each with the types it takes."""
    text = (ROOT / "src" / "pdui" / "pdui.h").read_text()
    body = re.search(r"// Sound\n(?://.*\n)+([\s\S]+?)\n// -{70,}", text).group(1)
    types = {m.group(1): m.group(0) for m in re.finditer(
        r"(?://.*\n)*typedef (?:enum|struct) \{[^}]*\} (\w+);", body)}
    sounds = []
    for m in re.finditer(r"((?://.*\n)+)((?!typedef)\w[^;{]*?(pdui_\w+)\([^;]*\);)", body):
        # Lines indented like code are an example, and the page has a sample.
        lines = [line[3:] for line in m.group(1).splitlines()]
        doc = " ".join(line for line in lines if not line.startswith("  ")).rstrip(":") + "."
        used = [types[name] for name in types if re.search(rf"\b{name}\b", m.group(2))]
        sounds.append({"name": m.group(3), "doc": doc.replace("..", "."),
                       "sig": "\n\n".join([m.group(2)] + used)})

    return sounds


def samples_from(file):
    """{function: (sample, helpers)} from a file in example/, so the code on a page
    is the code behind its picture or sound. The sample includes its callbacks; the
    helpers are what it uses from the top of the file, which all entries share."""
    text = (ROOT / "example" / file).read_text()
    source, table = text.split("static const struct {\n    const char* name;")
    chunks = {}  # name: definition, in file order
    for m in re.finditer(r"^static (?:[^;{]*?;.*|[^;]*?\{(?:.*;.*|(?: //.*)?\n(?:.*\n)*?\}.*))$", source, re.M):
        head = re.split(r"[=;{]", m.group(0))[0]
        name = re.search(r"(\w+)\(", head) or re.search(r"(\w+)(?:\[[^]]*\])*\s*$", head)
        chunks[name.group(1)] = m.group(0)

    names = list(chunks)
    shared = names[:next(i for i, name in enumerate(names) if name.startswith("s_"))]

    def uses(chunk):
        code = re.sub(r'"(?:\\.|[^"\\])*"|//.*|[.>]\w+', "", chunk)

        return set(re.findall(r"\w+", code)) & chunks.keys()

    samples = {}
    for widget, name in re.findall(r'\{ "(pdui_\w+)", (\w+),', table):
        found, queue = {name}, [name]
        while queue:
            new = uses(chunks[queue.pop()]) - found
            found |= new
            queue += new
        used = [key for key in chunks if key in found]
        samples[widget] = tuple("\n\n".join(chunks[key] for key in used if (key in shared) == top)
                                for top in (False, True))

    return samples


def sample_html(sample, helpers):
    body = ('<h2 class="subtitle">Sample</h2>'
            f'<pre class="code listing listing--sample">{html.escape(sample)}</pre>')

    if helpers:
        body += ('<details class="helpers"><summary class="helpers__toggle">Shared helpers'
                 f'</summary><pre class="code listing">{html.escape(helpers)}</pre></details>')

    return body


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


def player(name):
    """The recording from docs/record.py."""

    return (f'<audio class="player" controls preload="metadata" aria-label="{name}" '
            f'src="audio/{name}.mp3"></audio>')


VERSION = re.search(r'#define PDUI_VERSION "(.+?)"',
                    (ROOT / "src" / "pdui" / "pdui.h").read_text()).group(1)


def page(title, nav_html, body):
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title)} - pdui</title><style>{CSS}</style><script>{JS}</script></head>
<body class="page"><header class="header"><a class="header__link" href="index.html">pdui</a> <span class="header__version">v{VERSION}</span></header>
<div class="layout"><nav class="nav"><input class="nav__filter" aria-label="Filter" placeholder="Filter..." oninput="filterNav(this.value)">{nav_html}<script>restoreNav()</script></nav>
<main class="layout__main">{body}</main></div><footer class="footer">Unofficial. Playdate is a registered trademark of Panic.</footer></body></html>"""


def main():
    sections = parse_header()
    widgets = [w for _, group in sections for w in group]
    samples = samples_from("catalog.c")
    sounds = parse_sounds()
    sound_samples = samples_from("sounds.c")
    missing = [w["name"] for w in widgets if w["name"] not in samples]

    if missing:
        raise SystemExit(f"add to example/catalog.c: {', '.join(missing)}")

    if not sounds:
        raise SystemExit("found no functions in the Sound section of pdui.h")
    missing = [s["name"] for s in sounds if s["name"] not in sound_samples]

    if missing:
        raise SystemExit(f"add to example/sounds.c: {', '.join(missing)}")
    missing = [s["name"] for s in sounds if not (OUT / "audio" / f"{s['name']}.mp3").exists()]

    if missing:
        raise SystemExit(f"record with docs/record.py: {', '.join(missing)}")
    write_readme(sections)
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.html"):
        old.unlink()

    def nav(current=None):
        links = ['<a class="nav__link" href="index.html">Overview</a>',
                 '<a class="nav__link" href="index.html#sound">Sound</a>']
        for heading, group in (("Widgets", widgets), ("Sound", sounds)):
            links.append(f'<details class="nav__group" data-group="{heading}" open>'
                         f'<summary class="nav__heading" onclick="saveNav(this)">{heading}</summary>')
            for name in sorted(entry["name"] for entry in group):
                mark = ' nav__link--current" aria-current="page' if name == current else ""
                links.append(f'<a class="nav__link{mark}" href="{name}.html" data-name="{name}">{name}</a>')
            links.append("</details>")

        return "\n".join(links)

    body = ('<h1 class="title">pdui widgets</h1>'
            '<p class="text">Widgets in C for the Playdate, with the names of their Flutter equivalents. '
            'The pictures were taken on a Playdate. There are also <a class="text__link" href="#sound">'
            'sound functions</a>.</p>'
            '<p class="text">The <code class="code">arena</code> argument goes where Flutter has '
            '<code class="code">context</code>: pass the same one to every widget. The arena is the memory '
            'for the widgets, not a place in the tree.</p>')
    for title, group in sections:
        cards = "".join(
            f'<a class="card" href="{w["name"]}.html">{shot(w["name"])}'
            f'<code class="code card__name">{w["name"]}</code>'
            f'<span class="card__equivalent">{html.escape(w["flutter"])}</span></a>'
            for w in group)
        body += (f'<h2 class="subtitle">{html.escape(title)}</h2>'
                 f'<div class="catalog">{cards}</div>')
    cards = "".join(
        f'<div class="card"><a class="code card__name" href="{s["name"]}.html">{s["name"]}</a>'
        f'<p class="card__text">{md_inline(re.match(r".+?[.](?= |$)", s["doc"]).group(0))}</p>'
        f'{player(s["name"])}</div>' for s in sounds)
    body += ('<h2 class="subtitle" id="sound">Sound</h2>'
             '<p class="text">Notes, scales, chords and a metronome, played by the SDK synths. '
             f'The clips were recorded on a Playdate.</p><div class="catalog">{cards}</div>')
    (OUT / "index.html").write_text(page("Widgets", nav(), body))

    for w in widgets:
        equiv = (f'<p class="equivalent">Flutter: <b class="equivalent__name">'
                 f'{html.escape(w["flutter"])}</b></p>') if w["flutter"] else ""
        body = (f'<h1 class="title code">{w["name"]}</h1>{equiv}{shot(w["name"], scale=2)}'
                f'<pre class="code listing">{html.escape(w["sig"])}</pre>'
                f'<p class="text">{md_inline(w["doc"])}</p>{sample_html(*samples[w["name"]])}')
        (OUT / f"{w['name']}.html").write_text(page(w["name"], nav(w["name"]), body))

    for s in sounds:
        body = (f'<h1 class="title code">{s["name"]}</h1>{player(s["name"])}'
                f'<pre class="code listing">{html.escape(s["sig"])}</pre>'
                f'<p class="text">{md_inline(s["doc"])}</p>{sample_html(*sound_samples[s["name"]])}')
        (OUT / f"{s['name']}.html").write_text(page(s["name"], nav(s["name"]), body))

    print(f"generated {len(widgets) + len(sounds) + 1} pages in {OUT}, and the README table")


if __name__ == "__main__":
    main()
