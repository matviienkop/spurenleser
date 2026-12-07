"""Check the generated site without a browser or a network connection."""
from html.parser import HTMLParser
from pathlib import Path
import struct
from urllib.parse import unquote, urlsplit
from xml.etree import ElementTree

from build import LANGUAGES, PUBLIC, SECTIONS, SHOTS, SITE, lang_path


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__(convert_charrefs=True)
        self.tags = []
        self.feed(path.read_text(encoding="utf-8"))
        self.close()

    def handle_starttag(self, tag, attrs):
        self.tags.append((tag, dict(attrs)))

    def find(self, tag):
        return [attrs for name, attrs in self.tags if name == tag]


def check(condition, message):
    if not condition:
        raise ValueError(message)


def verify_local_reference(page, tag, attrs, key, ids):
    source = attrs[key]
    url = urlsplit(source)
    resource = tag in {"img", "script", "link"} and attrs.get("rel") not in {"alternate", "canonical"}
    if url.scheme or url.netloc:
        check(not resource and url.scheme == "https", f"{page}: unexpected external resource {source}")
        return
    check(not url.path.startswith("/"), f"{page}: link would leave the Pages project base: {source}")
    target = (page.parent / unquote(url.path)).resolve() if url.path else page
    check(target.is_relative_to(PUBLIC) and target.exists(), f"{page}: missing asset or page: {source}")
    if target.is_dir():
        check((target / "index.html").is_file(), f"{page}: missing index for {source}")
    if not url.path and url.fragment:
        check(url.fragment in ids, f"{page}: missing anchor {source}")
    if tag == "img":
        with target.open("rb") as image:
            header = image.read(24)
        if header.startswith(b"\x89PNG\r\n\x1a\n"):
            size = tuple(int(attrs[key]) for key in ("width", "height"))
            check(size == struct.unpack(">II", header[16:24]), f"{page}: wrong image dimensions for {source}")


def verify_page(lang, path):
    page = Page(path)
    check(page.find("html") == [{"lang": lang}], f"{path}: incorrect page language")
    check(len(page.find("h1")) == 1, f"{path}: expected one primary heading")
    check(len(page.find("dialog")) == 1, f"{path}: expected one screenshot dialog")
    ids = [attrs["id"] for _, attrs in page.tags if "id" in attrs]
    check(len(set(ids)) == len(ids), f"{path}: duplicate ids")
    check(set(SECTIONS).issubset(ids), f"{path}: missing required sections")
    links = page.find("link")
    canonical = [attrs["href"] for attrs in links if attrs["rel"] == "canonical"]
    check(canonical == [SITE + lang_path(lang)], f"{path}: incorrect canonical")
    alternates = {attrs["hreflang"]: attrs["href"] for attrs in links if attrs["rel"] == "alternate"}
    expected = {key: SITE + lang_path(key) for key in LANGUAGES}
    check(alternates == expected | {"x-default": SITE}, f"{path}: incorrect language alternates")
    current = [attrs["hreflang"] for attrs in page.find("a") if attrs.get("aria-current") == "page"]
    check(current == [lang], f"{path}: incorrect current language")
    screenshots = [attrs for attrs in page.find("img") if "/assets/" in attrs.get("src", "")]
    check(len(screenshots) == len(SHOTS) + 1, f"{path}: missing screenshot")
    check(all(attrs.get("alt", "").strip() for attrs in screenshots), f"{path}: missing screenshot alt text")
    zoom = [attrs for attrs in page.find("a") if attrs.get("class") == "shot-link"]
    check([attrs["href"] for attrs in zoom] == [attrs["src"] for attrs in screenshots],
          f"{path}: screenshot links must work without JavaScript")
    check(all(attrs.get("aria-label", "").strip() for attrs in zoom), f"{path}: missing screenshot link name")
    for tag, attrs in page.tags:
        for key in ("href", "src"):
            if key in attrs:
                verify_local_reference(path, tag, attrs, key, ids)


def main():
    expected = {".nojekyll", "app.js", "favicon.svg", "robots.txt", "sitemap.xml", "style.css"}
    expected.update(f"{lang_path(lang)}index.html" for lang in LANGUAGES)
    expected.update(f"assets/{key}.png" for key in SHOTS)
    public = list(PUBLIC.rglob("*"))
    check(not any(path.is_symlink() for path in public), "Unexpected symlink in the generated site")
    actual = {path.relative_to(PUBLIC).as_posix() for path in public if path.is_file()}
    check(actual == expected, f"Unexpected or missing output paths: {sorted(actual ^ expected)}")
    for lang in LANGUAGES:
        verify_page(lang, PUBLIC / lang_path(lang) / "index.html")
    sitemap = ElementTree.parse(PUBLIC / "sitemap.xml").getroot()
    found = {item.text for item in sitemap.iter("{http://www.sitemaps.org/schemas/sitemap/0.9}loc")}
    check(found == {SITE + lang_path(lang) for lang in LANGUAGES}, "Incorrect sitemap URL list")
    check(f"Sitemap: {SITE}sitemap.xml" in (PUBLIC / "robots.txt").read_text(encoding="utf-8"),
          "Missing sitemap in robots.txt")
    print("Validated all three pages, local links, screenshots, and language metadata")


if __name__ == "__main__":
    main()
