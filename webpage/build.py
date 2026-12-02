#!/usr/bin/env python3
"""Build the Bandicoot webpage.

Fills the marked content blocks in webpage/index.html with text taken from the
repository (Markdown files) and from GitHub (the latest stable release), and
writes the finished site to an output directory.

Markdown is rendered by the GitHub Markdown API, so the page matches what
GitHub shows for the same text. A GITHUB_TOKEN in the environment is used if
present (as in GitHub Actions); without one the requests are anonymous.

Usage:
    python3 webpage/build.py --out <output-dir> [--repo owner/name] [--ref main]
"""

import argparse
import html
import json
import os
import posixpath
import re
import shutil
import sys
import urllib.error
import urllib.request
from pathlib import Path

API = "https://api.github.com"
WEBPAGE_DIR = Path(__file__).resolve().parent
REPO_ROOT = WEBPAGE_DIR.parent

# Files in webpage/ that are build inputs only, not part of the site.
NOT_PUBLISHED = {"build.py"}


def api_request(path, payload=None):
    url = API + path
    data = None
    headers = {
        "Accept": "application/vnd.github+json",
        "User-Agent": "bandicoot-webpage-build",
        "X-GitHub-Api-Version": "2022-11-28",
    }
    token = os.environ.get("GITHUB_TOKEN")
    if token:
        headers["Authorization"] = "Bearer " + token
    if payload is not None:
        data = json.dumps(payload).encode("utf-8")
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(url, data=data, headers=headers)
    try:
        with urllib.request.urlopen(req, timeout=60) as resp:
            return resp.read().decode("utf-8")
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", "replace")
        sys.exit("ERROR: GitHub API %s %s failed: HTTP %d\n%s" % (
            "POST" if payload is not None else "GET", path, e.code, body))


def render_markdown(text, repo):
    return api_request("/markdown", {"text": text, "mode": "gfm", "context": repo})


def fix_links(fragment, repo, ref, source_dir):
    """Make repository-relative links and images work outside GitHub."""
    def repl(m):
        attr, url = m.group(1), m.group(2)
        if url.startswith("#"):
            # GitHub heading anchors are lower case; links to them may not be.
            return '%s="%s"' % (attr, url.lower())
        if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", url) or url.startswith("//"):
            return m.group(0)
        if url.startswith("/"):
            return '%s="https://github.com%s"' % (attr, url)
        path, _, anchor = url.partition("#")
        path = posixpath.normpath(posixpath.join(source_dir, path))
        if attr == "src":
            new = "https://raw.githubusercontent.com/%s/%s/%s" % (repo, ref, path)
        else:
            new = "https://github.com/%s/blob/%s/%s" % (repo, ref, path)
        if anchor:
            new += "#" + anchor
        return '%s="%s"' % (attr, new)

    fragment = re.sub(r'\b(href|src)="([^"]+)"', repl, fragment)
    # GitHub prefixes heading ids and relies on its own script to resolve them.
    return fragment.replace('id="user-content-', 'id="')


def demote_headings(fragment, levels):
    """Shift headings down so they sit under the page's own section heading."""
    def repl(m):
        return "<%sh%d" % (m.group(1), min(6, int(m.group(2)) + levels))
    return re.sub(r"<(/?)h([1-6])\b", repl, fragment)


def add_heading_ids(fragment, used):
    """Give headings GitHub-style ids so in-page links to them work."""
    def repl(m):
        level, attrs, inner = m.group(1), m.group(2), m.group(3)
        if re.search(r'\bid="', attrs):
            return m.group(0)
        text = html.unescape(re.sub(r"<[^>]+>", "", inner)).strip().lower()
        slug = re.sub(r"[^\w\- ]", "", text).replace(" ", "-")
        candidate, n = slug, 0
        while candidate in used:
            n += 1
            candidate = "%s-%d" % (slug, n)
        used.add(candidate)
        return '<h%s id="%s"%s>%s</h%s>' % (level, candidate, attrs, inner, level)
    return re.sub(r"<h([1-6])([^>]*)>(.*?)</h\1>", repl, fragment, flags=re.S)


def markdown_section(text, heading):
    """Text under the given heading, up to the next heading of any level."""
    lines = text.splitlines()
    start = None
    in_fence = False
    for i, line in enumerate(lines):
        if line.lstrip().startswith(("```", "~~~")):
            in_fence = not in_fence
            continue
        if in_fence or not re.match(r"#{1,6} ", line):
            continue
        if start is not None:
            return "\n".join(lines[start:i])
        if line.lstrip("#").strip() == heading:
            start = i + 1
    if start is None:
        sys.exit("ERROR: heading not found: %s" % heading)
    return "\n".join(lines[start:])


def from_repo_file(rel_path, repo, ref, section=None):
    text = (REPO_ROOT / rel_path).read_text(encoding="utf-8")
    if section is not None:
        text = markdown_section(text, section)
    fragment = render_markdown(text, repo)
    fragment = fix_links(fragment, repo, ref, posixpath.dirname(rel_path))
    return demote_headings(fragment, 2)


_latest = {}


def get_latest_release(repo):
    # releases/latest skips drafts and pre-releases.
    if repo not in _latest:
        _latest[repo] = json.loads(api_request("/repos/%s/releases/latest" % repo))
    return _latest[repo]


# Download buttons: label, short description, release file name suffix.
# The suffixes follow the names written by the packaging scripts.
DOWNLOADS = [
    ("macOS", "macOS 26, Apple Silicon", "-darwin-arm64.tar.gz"),
    ("Linux", "x86_64, Ubuntu 22.04 or newer", "-linux-x86_64.tar.gz"),
    ("Windows", "Windows 11, x86_64", "-windows-x86_64-setup.exe"),
]


def download_links(repo):
    rel = get_latest_release(repo)
    version = rel["tag_name"].lstrip("v")
    parts = ['<p class="download-title">Download Bandicoot %s</p>' % html.escape(version)]
    for label, desc, suffix in DOWNLOADS:
        asset = next((a for a in rel.get("assets", []) if a["name"].endswith(suffix)), None)
        if asset is None:
            # Not fatal: a platform's file may be uploaded after the release is published.
            print("::warning::latest release %s has no file ending in %s"
                  % (rel["tag_name"], suffix))
            parts.append('<span class="download-button unavailable">%s'
                         '<small>not in this release</small></span>' % html.escape(label))
            continue
        parts.append('<a class="download-button" href="%s">%s<small>%s</small></a>' % (
            html.escape(asset["browser_download_url"], quote=True),
            html.escape(label), html.escape(desc)))
    return "\n".join(parts)


def fill_block(page, name, content):
    begin = "<!-- BEGIN content: %s -->" % name
    end = "<!-- END content: %s -->" % name
    pattern = re.compile(r"([ \t]*)%s.*?%s" % (re.escape(begin), re.escape(end)), re.S)
    m = pattern.search(page)
    if not m:
        sys.exit("ERROR: content block not found in index.html: %s" % name)
    indent = m.group(1)
    replacement = "%s%s\n%s\n%s%s" % (indent, begin, content.strip(), indent, end)
    return page[:m.start()] + replacement + page[m.end():]


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", required=True, help="output directory for the built site")
    ap.add_argument("--repo", default="fraser-lab/bandicoot", help="GitHub owner/name")
    ap.add_argument("--ref", default="main", help="branch that repository links point to")
    args = ap.parse_args()

    # Content block name -> function producing its HTML.
    blocks = {
        "Download": lambda: download_links(args.repo),
        # The README's introduction: the text under its "# Bandicoot" title.
        "What is Bandicoot?": lambda: from_repo_file("README.md", args.repo, args.ref,
                                                     section="Bandicoot"),
        "Installing Bandicoot": lambda: from_repo_file("INSTALL.md", args.repo, args.ref),
    }

    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    for item in WEBPAGE_DIR.iterdir():
        if item.name in NOT_PUBLISHED or item.name.startswith("."):
            continue
        if item.is_dir():
            shutil.copytree(item, out / item.name, dirs_exist_ok=True)
        else:
            shutil.copy2(item, out / item.name)

    page = (WEBPAGE_DIR / "index.html").read_text(encoding="utf-8")
    used_ids = set(re.findall(r'\bid="([^"]+)"', page))
    for name, make in blocks.items():
        page = fill_block(page, name, add_heading_ids(make(), used_ids))
    (out / "index.html").write_text(page, encoding="utf-8")
    print("Built site in %s" % out)


if __name__ == "__main__":
    main()
