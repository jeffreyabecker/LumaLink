#!/usr/bin/env python3
"""Fetch the runtime OpenAPI document from a running native app and generate web API surface.

Usage: fetch_runtime_openapi.py [--url URL] [--root ROOT]

- Fetches URL (default http://localhost:6402/api/openapi.json)
- Writes web/build-generated/http-openapi.json under ROOT (default repo root)
- Invokes tools/gen_web_http_api.py --root ROOT to produce the web API surface
"""
from __future__ import annotations
import argparse
import json
import subprocess
import sys
from pathlib import Path
from urllib.request import urlopen, Request
from urllib.error import URLError, HTTPError


def fetch_openapi(url: str) -> str:
    req = Request(url, headers={"User-Agent": "lumalink-openapi-fetcher/1.0"})
    with urlopen(req, timeout=10) as resp:
        return resp.read().decode("utf-8")


def write_file(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    print(f"Wrote {path}")


def run_gen_web(root: Path) -> int:
    script = root / "tools" / "gen_web_http_api.py"
    if not script.exists():
        print(f"gen_web_http_api.py not found at {script}", file=sys.stderr)
        return 2
    cmd = [sys.executable, str(script), "--root", str(root)]
    print("Running:", " ".join(cmd))
    return subprocess.call(cmd)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", default="http://localhost:6402/api/openapi.json")
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])

    args = parser.parse_args()
    try:
        body = fetch_openapi(args.url)
    except HTTPError as e:
        print(f"HTTP error fetching {args.url}: {e}", file=sys.stderr)
        return 3
    except URLError as e:
        print(f"Network error fetching {args.url}: {e}", file=sys.stderr)
        return 4
    except Exception as e:
        print(f"Unexpected error: {e}", file=sys.stderr)
        return 5

    # Validate JSON
    try:
        parsed = json.loads(body)
    except Exception as e:
        print(f"Failed to parse JSON from {args.url}: {e}", file=sys.stderr)
        return 6

    out_path = args.root / "web" / "build-generated" / "http-openapi.json"
    write_file(out_path, json.dumps(parsed, indent=2, ensure_ascii=False) + "\n")

    rc = run_gen_web(args.root)
    return rc


if __name__ == "__main__":
    raise SystemExit(main())
