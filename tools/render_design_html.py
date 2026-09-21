#!/usr/bin/env python3
# Copyright 2026 Kinexon Simulation Platform. All rights reserved.
#
# Regenerates docs/DESIGN_SIMPLE.html from docs/DESIGN_SIMPLE.md so the two never drift apart.
# The HTML <head> (styles, KaTeX setup) and nav bar are kept; only the generated body is replaced.
#
# Requires pandoc (e.g. `sudo apt-get install pandoc`). Usage: python3 tools/render_design_html.py

import pathlib
import subprocess

ROOT = pathlib.Path(__file__).resolve().parent.parent
MARKDOWN = ROOT / "docs" / "DESIGN_SIMPLE.md"
HTML = ROOT / "docs" / "DESIGN_SIMPLE.html"
BEGIN = "<!-- BEGIN GENERATED CONTENT: edit docs/DESIGN_SIMPLE.md, then run tools/render_design_html.py -->"
END = "<!-- END GENERATED CONTENT -->"


def main() -> None:
    current = HTML.read_text(encoding="utf-8")
    if BEGIN in current:
        head = current.split(BEGIN)[0]
    else:
        # First run: keep everything up to and including the nav bar of the hand-written page.
        nav_start = current.index('<div class="nav-bar">')
        head = current[: current.index("</div>", nav_start) + len("</div>")] + "\n\n"

    # GitHub-flavoured Markdown with $...$ / $$...$$ math; --mathjax emits \(...\) and \[...\],
    # which the KaTeX auto-render script in the page head is configured to pick up.
    body = subprocess.run(
        ["pandoc", "-f", "gfm+tex_math_dollars", "-t", "html", "--mathjax", str(MARKDOWN)],
        capture_output=True,
        text=True,
        check=True,
    ).stdout

    HTML.write_text(f"{head}{BEGIN}\n{body}{END}\n\n</body>\n</html>\n", encoding="utf-8", newline="\n")
    print(f"Wrote {HTML.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
