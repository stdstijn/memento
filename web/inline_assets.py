# PlatformIO pre-build script: writes portal.bundle.html, the page with its stylesheets and scripts
# inline in the order portal.html lists them, so the device serves the whole page in one request
# instead of one per file (its web server closes the connection after every reply).

import re
from pathlib import Path

Import("env")  # noqa: F821 (provided by PlatformIO's SCons)

web_folder = Path(env.subst("$PROJECT_DIR")) / "web"  # noqa: F821
page_path = web_folder / "portal.html"
bundle_path = web_folder / "portal.bundle.html"

stylesheet_tag = re.compile(r'[ \t]*<link rel="stylesheet" href="/([\w./]+)">\n')
script_tag = re.compile(r'[ \t]*<script src="/([\w./]+)"></script>\n')


# Replaces the tags with one `element` holding the files in tag order, where the first tag was.
def inline_files(page, tag, element, file_marker):
    names = tag.findall(page)
    if not names:
        raise SystemExit(f"{page_path}: no <{element}> files to inline")

    parts = []
    for name in names:
        text = (web_folder / name).read_text(encoding="utf-8")
        if f"</{element}" in text:
            raise SystemExit(f"{name}: '</{element}' would end the inline <{element}> early")
        parts.append(file_marker.format(name) + "\n" + text)

    first_tag = tag.search(page)
    inline = f"<{element}>\n" + "\n".join(parts) + f"</{element}>\n"

    return page[: first_tag.start()] + inline + tag.sub("", page[first_tag.start() :]), len(names)


def inline_assets():
    page = page_path.read_text(encoding="utf-8")
    page, stylesheets = inline_files(page, stylesheet_tag, "style", "/* ==== {} ==== */")
    page, scripts = inline_files(page, script_tag, "script", "// ==== {} ====")

    # Only a changed page is written, so an unchanged page does not relink the firmware.
    if not bundle_path.exists() or bundle_path.read_text(encoding="utf-8") != page:
        bundle_path.write_text(page, encoding="utf-8")
        print(f"Inlined {stylesheets} stylesheets and {scripts} scripts into {bundle_path.name}")


inline_assets()
