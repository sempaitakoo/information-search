#!/usr/bin/env python3
import asyncio
import hashlib
import os
import re
import sqlite3
import sys
import time
import xml.etree.ElementTree as ET

import aiohttp
import yaml


def load_config(path):
    with open(path, "r") as f:
        return yaml.safe_load(f)


def init_db(db_path):
    os.makedirs(os.path.dirname(db_path), exist_ok=True)
    conn = sqlite3.connect(db_path)
    conn.execute("PRAGMA journal_mode=WAL")
    conn.execute("""
        CREATE TABLE IF NOT EXISTS pages (
            url        TEXT PRIMARY KEY,
            raw_html   TEXT,
            source     TEXT,
            crawled_at INTEGER,
            content_hash TEXT,
            title      TEXT
        )
    """)
    conn.commit()
    return conn


def normalize_url(url):
    url = url.strip()
    url = re.sub(r'#.*$', '', url)
    url = re.sub(r'\?utm_[^&]*&?', '?', url)
    url = re.sub(r'\?$', '', url)
    if url.endswith('/') and url.count('/') > 3:
        url = url.rstrip('/')
    return url


async def fetch(session, url, user_agent, retries=2):
    headers = {"User-Agent": user_agent}
    for attempt in range(retries + 1):
        try:
            async with session.get(url, headers=headers, timeout=aiohttp.ClientTimeout(total=30)) as resp:
                if resp.status == 200:
                    text = await resp.text(errors="replace")
                    return text
                if resp.status == 429 or resp.status >= 500:
                    await asyncio.sleep(2 * (attempt + 1))
                    continue
                return None
        except (aiohttp.ClientError, asyncio.TimeoutError):
            if attempt < retries:
                await asyncio.sleep(1 * (attempt + 1))
        except Exception:
            pass
    return None


async def fetch_sitemap(session, url, user_agent):
    xml_text = await fetch(session, url, user_agent)
    if not xml_text:
        return [], []

    sub_sitemaps = []
    page_urls = []

    try:
        root = ET.fromstring(xml_text)
    except ET.ParseError:
        return [], []

    ns = ""
    tag = root.tag
    if tag.startswith("{"):
        ns = tag.split("}")[0] + "}"

    for elem in root.iter(ns + "sitemap"):
        loc = elem.find(ns + "loc")
        if loc is not None and loc.text:
            sub_sitemaps.append(loc.text.strip())

    for elem in root.iter(ns + "url"):
        loc = elem.find(ns + "loc")
        if loc is not None and loc.text:
            page_urls.append(loc.text.strip())

    return sub_sitemaps, page_urls


async def discover_urls(session, source, user_agent):
    urls = []
    visited = set()
    queue = [source["sitemap"]]

    while queue:
        sm_url = queue.pop(0)
        if sm_url in visited:
            continue
        visited.add(sm_url)
        print(f"  [sitemap] {sm_url}")

        subs, pages = await fetch_sitemap(session, sm_url, user_agent)
        queue.extend(subs)

        domain = source.get("domain", "")
        url_filter = source.get("url_filter", "")
        for u in pages:
            u = normalize_url(u)
            if domain and domain not in u:
                continue
            if url_filter and url_filter not in u:
                continue
            urls.append(u)

        if len(urls) >= source.get("target", 50000):
            break

    return urls


async def crawl_source(session, conn, source, cfg):
    ua = cfg["logic"]["user_agent"]
    delay = source.get("delay", cfg["logic"]["delay"])
    batch_size = source.get("batch_size", cfg["logic"]["batch_size"])
    max_conc = source.get("max_concurrent", cfg["logic"]["max_concurrent"])
    recrawl_seconds = cfg["logic"].get("recrawl_days", 7) * 86400

    print(f"\n=== Source: {source['name']} ===")
    urls = await discover_urls(session, source, ua)
    target = source.get("target", len(urls))
    urls = urls[:target]
    print(f"  Discovered {len(urls)} URLs (target {target})")

    existing = set()
    cursor = conn.execute("SELECT url, crawled_at FROM pages WHERE source = ?", (source["name"],))
    now = int(time.time())
    stale = []
    for row in cursor:
        existing.add(row[0])
        if now - row[1] > recrawl_seconds:
            stale.append(row[0])

    new_urls = [u for u in urls if u not in existing]
    print(f"  New: {len(new_urls)}, Stale (re-crawl): {len(stale)}")
    to_fetch = new_urls + stale

    sem = asyncio.Semaphore(max_conc)
    fetched = 0

    async def process_url(url):
        nonlocal fetched
        async with sem:
            html = await fetch(session, url, ua)
            if not html:
                return
            if len(html) < cfg["logic"].get("min_text_length", 200):
                return

            content_hash = hashlib.md5(html.encode("utf-8", errors="replace")).hexdigest()

            old = conn.execute("SELECT content_hash FROM pages WHERE url = ?", (url,)).fetchone()
            if old and old[0] == content_hash:
                conn.execute("UPDATE pages SET crawled_at = ? WHERE url = ?", (int(time.time()), url))
                return

            title = ""
            ti = html.find("<title")
            if ti >= 0:
                ts = html.find(">", ti)
                te = html.find("</title", ts)
                if ts >= 0 and te >= 0:
                    title = html[ts + 1:te].strip()

            conn.execute("""
                INSERT OR REPLACE INTO pages (url, raw_html, source, crawled_at, content_hash, title)
                VALUES (?, ?, ?, ?, ?, ?)
            """, (url, html, source["name"], int(time.time()), content_hash, title))
            fetched += 1

            if fetched % 100 == 0:
                conn.commit()
                print(f"  Fetched {fetched}...")

            if delay > 0:
                await asyncio.sleep(delay)

    for i in range(0, len(to_fetch), batch_size):
        batch = to_fetch[i:i + batch_size]
        tasks = [process_url(u) for u in batch]
        await asyncio.gather(*tasks)
        conn.commit()

    conn.commit()
    total = conn.execute("SELECT COUNT(*) FROM pages WHERE source = ?", (source["name"],)).fetchone()[0]
    print(f"  Done: fetched {fetched} new/updated. Total in DB for '{source['name']}': {total}")


async def main(config_path):
    cfg = load_config(config_path)
    conn = init_db(cfg["db"]["path"])

    connector = aiohttp.TCPConnector(limit=cfg["logic"]["max_concurrent"], ssl=False)
    async with aiohttp.ClientSession(connector=connector) as session:
        for source in cfg["sources"]:
            await crawl_source(session, conn, source, cfg)

    total = conn.execute("SELECT COUNT(*) FROM pages").fetchone()[0]
    print(f"\n=== Total pages in DB: {total} ===")
    conn.close()


if __name__ == "__main__":
    config_path = sys.argv[1] if len(sys.argv) > 1 else "config.yaml"
    asyncio.run(main(config_path))
