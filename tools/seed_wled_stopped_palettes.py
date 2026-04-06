from __future__ import annotations

import argparse
import json
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
DEFAULT_SOURCE = ROOT / "docs" / "vendor" / "wled-builtin-gradient-palettes.md"
DEFAULT_OUTPUT = ROOT / "data" / "preset-store" / "palettes" / "stops"

TABLE_ROW_PATTERN = re.compile(
    r"^\|\s*(?P<palette_id>\d+)\s*\|\s*(?P<gradient_index>\d+)\s*\|\s*(?P<label>.*?)\s*\|\s*`(?P<symbol>[^`]+)`\s*\|\s*(?P<stops>.*?)\s*\|$"
)
STOP_PATTERN = re.compile(r"\((?P<index>\d+):(?P<r>\d+),(?P<g>\d+),(?P<b>\d+)\)")


def slugify(value: str) -> str:
    normalized = re.sub(r"[^a-z0-9]+", "-", value.lower()).strip("-")
    return normalized or "palette"


def rgb_to_hex(red: int, green: int, blue: int) -> str:
    return f"{red:02X}{green:02X}{blue:02X}"


def parse_source_document(path: Path) -> list[dict[str, object]]:
    records: list[dict[str, object]] = []

    for raw_line in path.read_text(encoding="utf-8").splitlines():
        match = TABLE_ROW_PATTERN.match(raw_line.strip())
        if not match:
            continue

        palette_id = int(match.group("palette_id"))
        label = match.group("label").strip()
        if label.startswith("AudioResponsive"):
            continue

        symbol = match.group("symbol").strip()
        stop_matches = list(STOP_PATTERN.finditer(match.group("stops")))
        if not stop_matches:
            continue

        encoded_stops = "|".join(
            f"{int(stop.group('index'))},{rgb_to_hex(int(stop.group('r')), int(stop.group('g')), int(stop.group('b')))}"
            for stop in stop_matches
        )

        records.append(
            {
                "palette_id": palette_id,
                "display_name": label,
                "id": f"wled-{palette_id:02d}-{slugify(label)}",
                "symbol": symbol,
                "stops": encoded_stops,
            }
        )

    return records


def write_palette_records(records: list[dict[str, object]], output_dir: Path) -> None:
    output_dir.mkdir(parents=True, exist_ok=True)

    for existing in output_dir.iterdir():
        if existing.is_file() and existing.name.startswith("wled-"):
            existing.unlink()

    for record in records:
        payload = {
            "schemaVersion": 1,
            "kind": "stopped-palette",
            "id": record["id"],
            "displayName": record["display_name"],
            "stops": record["stops"],
        }

        destination = output_dir / str(record["id"])
        destination.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Seed stopped-palette preset records from the WLED gradient vendor doc.")
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE, help="Path to the WLED gradient palette markdown source.")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="Directory to write preset-store stopped palette files into.")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    source_path = args.source.resolve()
    output_dir = args.output.resolve()

    if not source_path.exists():
        raise FileNotFoundError(f"WLED palette source document not found: {source_path}")

    records = parse_source_document(source_path)
    if not records:
        raise RuntimeError(f"No WLED palette rows found in source document: {source_path}")

    write_palette_records(records, output_dir)
    print(f"Seeded {len(records)} WLED stopped palettes into {output_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())