#!/usr/bin/env python3
"""Fetch the running native app's OpenAPI JSON and persist it for frontend codegen.

Usage:
  python tools/export_runtime_openapi.py --url http://localhost:6402/api/openapi.json --output web/build-generated/http-openapi.json

The script writes the fetched JSON to the output path and exits non-zero on failure.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen


def fetch_openapi(url: str) -> dict:
    req = Request(url, headers={"User-Agent": "lumalink-export-openapi/1.0"})
    with urlopen(req, timeout=10) as resp:
        payload = resp.read().decode("utf-8")
    try:
        return json.loads(payload)
    except json.JSONDecodeError as exc:
        raise ValueError(f"Failed to parse JSON from {url}: {exc}") from exc


def write_output(doc: dict, dest: Path) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(json.dumps(doc, indent=2, ensure_ascii=False), encoding="utf-8")


def _parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument(
        "--url",
        type=str,
        default="http://localhost:6402/api/openapi.json",
        help="OpenAPI JSON URL to fetch",
    )
    p.add_argument(
        "--output",
        type=Path,
        default=Path("web/build-generated/http-openapi.json"),
        help="Local path to write the OpenAPI JSON into",
    )
    return p.parse_args()


def main() -> int:
    args = _parse_args()
    try:
        doc = fetch_openapi(args.url)
    except (HTTPError, URLError) as exc:
        print(f"Failed to fetch OpenAPI from {args.url}: {exc}", file=sys.stderr)
        return 2
    except ValueError as exc:
        print(str(exc), file=sys.stderr)
        return 3

    try:
        write_output(doc, args.output)
    except Exception as exc:
        print(f"Failed to write OpenAPI to {args.output}: {exc}", file=sys.stderr)
        return 4

    print(f"Wrote OpenAPI spec to: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
