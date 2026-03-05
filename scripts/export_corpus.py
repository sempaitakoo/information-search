#!/usr/bin/env python3
import os
import re
import sqlite3
import sys

from bs4 import BeautifulSoup


def extract_text(html, source):
    soup = BeautifulSoup(html, "lxml")

    for tag in soup(["script", "style", "nav", "header", "footer", "aside",
                      "form", "iframe", "noscript", "svg", "figure", "figcaption"]):
        tag.decompose()

    article = soup.find("article")
    if not article:
        article = soup.find("main")
    if not article:
        article = soup.find("div", class_=re.compile(r"(article|post|entry|content)", re.I))
    if not article:
        article = soup.body if soup.body else soup

    paragraphs = article.find_all(["p", "li"])
    lines = []
    for p in paragraphs:
        text = p.get_text(separator=" ", strip=True)
        text = re.sub(r'\s+', ' ', text).strip()
        if len(text) > 30:
            lines.append(text)

    return " ".join(lines)


def extract_title(html, db_title):
    if db_title and len(db_title.strip()) > 3:
        title = db_title.strip()
        for sep in [" | ", " - ", " – ", " — ", " :: "]:
            if sep in title:
                title = title.split(sep)[0].strip()
        return title

    soup = BeautifulSoup(html, "lxml")
    h1 = soup.find("h1")
    if h1:
        return h1.get_text(strip=True)
    t = soup.find("title")
    if t:
        return t.get_text(strip=True)
    return "Untitled"


def main():
    db_path = sys.argv[1] if len(sys.argv) > 1 else "store/astro.db"
    out_dir = sys.argv[2] if len(sys.argv) > 2 else "corpus"
    min_text = int(sys.argv[3]) if len(sys.argv) > 3 else 200

    os.makedirs(out_dir, exist_ok=True)

    conn = sqlite3.connect(db_path)
    cursor = conn.execute("SELECT url, raw_html, source, title FROM pages ORDER BY url")

    doc_id = 0
    total_raw = 0
    total_text = 0

    for url, html, source, db_title in cursor:
        body = extract_text(html, source)
        if len(body) < min_text:
            continue

        title = extract_title(html, db_title)
        fname = os.path.join(out_dir, f"{doc_id:06d}.txt")

        with open(fname, "w", encoding="utf-8") as f:
            f.write(title + "\n")
            f.write(url + "\n")
            f.write(body + "\n")

        total_raw += len(html)
        total_text += len(body)
        doc_id += 1

        if doc_id % 5000 == 0:
            print(f"  Exported {doc_id} docs...")

    conn.close()

    avg_text = total_text / doc_id if doc_id else 0
    print(f"\nCorpus statistics:")
    print(f"  Documents:    {doc_id}")
    print(f"  Raw HTML:     {total_raw / 1024 / 1024:.1f} MB")
    print(f"  Clean text:   {total_text / 1024 / 1024:.1f} MB")
    print(f"  Avg doc text: {avg_text:.0f} bytes")


if __name__ == "__main__":
    main()
