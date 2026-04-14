from __future__ import annotations

import argparse
from pathlib import Path


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Generate the consolidated native test registry header.")
    parser.add_argument("--root", required=True, help="Repository root path.")
    parser.add_argument("--output", required=True, help="Header output path.")
    parser.add_argument("--source", dest="sources", action="append", default=[], help="Test source file.")
    return parser.parse_args()


def render_header(root: Path, sources: list[Path]) -> str:
    ordered_entries: list[tuple[str, str, str]] = []
    seen_stems: set[str] = set()

    for source in sources:
        stem = source.stem
        if stem == "test_main":
            continue
        if stem in seen_stems:
            raise ValueError(f"Duplicate native test stem '{stem}' from '{source}'.")

        seen_stems.add(stem)
        ordered_entries.append((stem, f"run_{stem}", source.relative_to(root).as_posix()))

    lines = [
        "#pragma once",
        "",
        "#include <array>",
        "",
    ]

    for stem, symbol, relative_path in ordered_entries:
        lines.append(f"int {symbol}(); // {relative_path}")

    lines.extend([
        "",
        "namespace lumalink::test",
        "{",
        "",
        "struct SuiteRunner",
        "{",
        "    const char* name;",
        "    int (*run)();",
        "};",
        "",
    ])

    if ordered_entries:
        lines.extend([
            "",
            f"inline constexpr std::array<SuiteRunner, {len(ordered_entries)}> RegisteredSuites = {{{{",
        ])
        for index, (stem, symbol, _) in enumerate(ordered_entries):
            suffix = "," if index < len(ordered_entries) - 1 else ""
            lines.append(f'    {{"{stem}", ::{symbol}}}{suffix}')
        lines.extend([
            "}};",
            "",
            "} // namespace lumalink::test",
            "",
        ])
    else:
        lines.extend([
            "inline constexpr std::array<SuiteRunner, 0> RegisteredSuites{};",
            "",
            "} // namespace lumalink::test",
            "",
        ])

    return "\n".join(lines)


def main() -> int:
    args = parse_args()
    root = Path(args.root).resolve()
    sources = [Path(source).resolve() for source in args.sources]
    output = Path(args.output).resolve()

    header = render_header(root, sources)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())