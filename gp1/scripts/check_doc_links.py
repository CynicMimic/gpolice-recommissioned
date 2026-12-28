#!/usr/bin/env python3
"""Check local Markdown destinations in a prepared checkout. Requires markdown-it-py."""
import argparse
from collections import Counter
from functools import lru_cache
from html.parser import HTMLParser
from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import unquote, urlsplit

from markdown_it import MarkdownIt

ROOT = Path(__file__).resolve().parents[1]
MARKDOWN = MarkdownIt('commonmark').enable('table')
# A redacted prefix followed by a suffix can turn the whole link into plain text.
PLACEHOLDER = re.compile(r'\]\(<{1,2}(?:PRIVATE_PATH|PROJECT_ROOT|USER_HOME)>')


class References(HTMLParser):
    """Read rendered links, explicit anchors and GitHub-style heading fragments."""

    def __init__(self):
        super().__init__()
        self.links = []
        self.placeholders = 0
        self.in_code = False
        self.anchors = set()
        self.heading = None
        self.counts = Counter()

    def handle_starttag(self, tag, attrs):
        if tag == 'code':
            self.in_code = True
        attributes = dict(attrs)
        for key in ('id', 'name'):
            if attributes.get(key):
                self.anchors.add(attributes[key])
        for key in ('href', 'src'):
            if attributes.get(key):
                self.links.append(attributes[key])
        if re.fullmatch(r'h[1-6]', tag):
            self.heading = []

    def handle_data(self, data):
        if not self.in_code:
            self.placeholders += len(PLACEHOLDER.findall(data))
        if self.heading is not None:
            self.heading.append(data)

    def handle_endtag(self, tag):
        if tag == 'code':
            self.in_code = False
        if self.heading is not None and re.fullmatch(r'h[1-6]', tag):
            text = ''.join(self.heading).strip().lower()
            slug = re.sub(r'[^\w -]', '', text).replace(' ', '-')
            number = self.counts[slug]
            self.anchors.add(f'{slug}-{number}' if number else slug)
            self.counts[slug] += 1
            self.heading = None


@lru_cache(maxsize=None)
def references(path):
    page = References()
    page.feed(MARKDOWN.render(path.read_text(encoding='utf-8')))
    page.close()
    return page


def check(paths):
    checked = errors = 0
    for source in paths:
        page = references(source)
        name = source.relative_to(ROOT) if source.is_relative_to(ROOT) else source.name
        if page.placeholders:
            print(f'{name}: {page.placeholders} redacted link destinations')
            errors += page.placeholders
        for link in page.links:
            url = urlsplit(link)
            if url.scheme or url.netloc:
                continue
            checked += 1
            target = (source.parent / unquote(url.path)).resolve() if url.path else source
            if not target.exists():
                problem = 'missing file'
            elif (url.fragment and target.suffix.lower() == '.md'
                  and unquote(url.fragment) not in references(target).anchors):
                problem = 'missing anchor'
            else:
                continue
            print(f'{name}: {problem} {link}')
            errors += 1
    print(f'{len(paths)} documents, {checked} local links, {errors} errors')
    return int(errors != 0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='*', type=Path, help='Defaults to all non-ignored Markdown in GP1')
    args = parser.parse_args()
    if args.files:
        documents = [path.resolve() for path in args.files]
    else:
        files = subprocess.check_output(
            ['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard', '--', '*.md'],
            cwd=ROOT, text=True)
        documents = [ROOT / name for name in files.split('\0') if name]
    sys.exit(check(documents))
