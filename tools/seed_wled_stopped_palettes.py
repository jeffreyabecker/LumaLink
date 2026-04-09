from __future__ import annotations

import argparse
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
DEFAULT_SOURCE = ROOT / "docs" / "vendor" / "wled-builtin-gradient-palettes.md"
DEFAULT_OUTPUT = ROOT / "data" / "config" / "palettes"

TABLE_ROW_PATTERN = re.compile(
    r"^\|\s*(?P<palette_id>\d+)\s*\|\s*(?P<gradient_index>\d+)\s*\|\s*(?P<label>.*?)\s*\|\s*`(?P<symbol>[^`]+)`\s*\|\s*(?P<stops>.*?)\s*\|$"
)
STOP_PATTERN = re.compile(r"\((?P<index>\d+):(?P<r>\d+),(?P<g>\d+),(?P<b>\d+)\)")


def normalize_display_name(value: str) -> str:
    normalized = value.strip()
    normalized = re.sub(r"^wled\s+", "", normalized, flags=re.IGNORECASE)
    return normalized


def should_skip_palette(label: str, symbol: str) -> bool:
    normalized_label = normalize_display_name(label)
    normalized_symbol = symbol.strip().lower()

    if normalized_label.lower().startswith("audioresponsive"):
        return True

    if normalized_symbol == "audio_responsive_gp":
        return True

    return False


def slugify(value: str) -> str:
    normalized = re.sub(r"[^a-z0-9]+", "-", value.lower()).strip("-")
    return normalized or "palette"


def rgb_to_hex(red: int, green: int, blue: int) -> str:
    return f"{red:02X}{green:02X}{blue:02X}"


def encode_msgpack(value: object) -> bytes:
    if isinstance(value, dict):
        items = list(value.items())
        length = len(items)
        if length >= 16:
            raise ValueError("Only small maps are supported by the stopped-palette seeding tool")

        payload = bytearray([0x80 | length])
        for key, item_value in items:
            payload.extend(encode_msgpack(str(key)))
            payload.extend(encode_msgpack(item_value))
        return bytes(payload)

    if isinstance(value, list):
        length = len(value)
        if length >= 16:
            raise ValueError("Only small arrays are supported by the stopped-palette seeding tool")

        payload = bytearray([0x90 | length])
        for item in value:
            payload.extend(encode_msgpack(item))
        return bytes(payload)

    if isinstance(value, int):
        if 0 <= value <= 0x7F:
            return bytes([value])
        if value <= 0xFF:
            return bytes([0xCC, value])
        if value <= 0xFFFF:
            return bytes([0xCD]) + value.to_bytes(2, byteorder="big")
        raise ValueError("Only non-negative integers up to uint16 are supported by the stopped-palette seeding tool")

    if isinstance(value, str):
        encoded = value.encode("utf-8")
        length = len(encoded)
        if length <= 31:
            return bytes([0xA0 | length]) + encoded
        if length <= 0xFF:
            return bytes([0xD9, length]) + encoded
        if length <= 0xFFFF:
            return bytes([0xDA]) + length.to_bytes(2, byteorder="big") + encoded
        raise ValueError("String too large for stopped-palette seeding tool")

    raise TypeError(f"Unsupported value for msgpack encoding: {type(value)!r}")


def parse_source_document(path: Path) -> list[dict[str, object]]:
    records: list[dict[str, object]] = []

    for raw_line in path.read_text(encoding="utf-8").splitlines():
        match = TABLE_ROW_PATTERN.match(raw_line.strip())
        if not match:
            continue

        palette_id = int(match.group("palette_id"))
        label = match.group("label").strip()
        symbol = match.group("symbol").strip()
        if should_skip_palette(label, symbol):
            continue

        display_name = normalize_display_name(label)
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
                "display_name": display_name,
                "id": f"wled-{palette_id:02d}-{slugify(display_name)}",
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
        destination.write_bytes(encode_msgpack(payload))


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