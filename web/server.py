#!/usr/bin/env python3
import json
import os
import subprocess

from bottle import Bottle, request, template, static_file, TEMPLATE_PATH

app = Bottle()

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
TEMPLATE_PATH.insert(0, os.path.join(BASE_DIR, "views"))

SEARCH_BIN = os.environ.get("SEARCH_BIN", os.path.join(BASE_DIR, "..", "core", "search_cli"))
INDEX_FILE = os.environ.get("INDEX_FILE", os.path.join(BASE_DIR, "..", "index.bin"))
PAGE_SIZE = 50


def run_search(query):
    try:
        result = subprocess.run(
            [SEARCH_BIN, INDEX_FILE, "--json"],
            input=query + "\n",
            capture_output=True,
            text=True,
            timeout=10
        )
        if result.returncode != 0:
            return None
        return json.loads(result.stdout.strip())
    except Exception:
        return None


@app.route("/")
def home():
    return template("home")


@app.route("/search")
def search():
    query = request.params.get("q", "").strip()
    page = int(request.params.get("page", "1"))
    if not query:
        return template("home")

    data = run_search(query)
    if data is None:
        return template("results", query=query, results=[], total=0,
                         page=1, pages=0, time_ms=0)

    all_results = data.get("results", [])
    total = data.get("count", len(all_results))
    time_ms = data.get("time_ms", 0)

    pages = (total + PAGE_SIZE - 1) // PAGE_SIZE
    if page < 1:
        page = 1
    start = (page - 1) * PAGE_SIZE
    end = start + PAGE_SIZE
    page_results = all_results[start:end]

    return template("results", query=query, results=page_results,
                     total=total, page=page, pages=pages, time_ms=time_ms)


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=8080, debug=True, reloader=False)
