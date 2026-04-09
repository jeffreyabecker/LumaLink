#!/usr/bin/env python3
"""Compatibility wrapper for the consolidated OpenAPI fetch-and-generate pipeline."""

from __future__ import annotations

from gen_web_http_api import main


if __name__ == "__main__":
    raise SystemExit(main())
