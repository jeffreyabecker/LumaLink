from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path


RENDER_LINE_PATTERN = re.compile(
    r"Rendered segment (?P<segment>\S+) tick=(?P<tick>\d+) pixelCount=(?P<pixel_count>\d+) pixels=\[(?P<pixels>.*)\]"
)


@dataclass(frozen=True)
class RenderRecord:
    line_number: int
    segment_key: str
    tick: int
    pixel_count: int
    pixels_text: str


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Check that traced render segment pixel payloads stay identical across renders."
    )
    parser.add_argument(
        "log_path",
        nargs="?",
        default=r"C:\ode\pled\.out\app_runtime_data\logs\native-app-stderr.log",
        help="Path to the native app stderr log.",
    )
    parser.add_argument(
        "--segment",
        dest="segments",
        action="append",
        default=[],
        help="Only validate the named segment. Repeat to validate multiple segments.",
    )
    parser.add_argument(
        "--show-matching-summary",
        action="store_true",
        help="Print one success line per segment when all renders match.",
    )
    return parser.parse_args()


def load_render_records(log_path: Path) -> list[RenderRecord]:
    records: list[RenderRecord] = []

    with log_path.open("r", encoding="utf-8", errors="replace") as handle:
        for line_number, raw_line in enumerate(handle, start=1):
            match = RENDER_LINE_PATTERN.search(raw_line)
            if match is None:
                continue

            records.append(
                RenderRecord(
                    line_number=line_number,
                    segment_key=match.group("segment"),
                    tick=int(match.group("tick")),
                    pixel_count=int(match.group("pixel_count")),
                    pixels_text=match.group("pixels").strip(),
                )
            )

    return records


def build_mismatch_message(reference: RenderRecord, candidate: RenderRecord) -> str:
    reference_pixels = reference.pixels_text.split()
    candidate_pixels = candidate.pixels_text.split()
    compare_count = min(len(reference_pixels), len(candidate_pixels))

    for index in range(compare_count):
        if reference_pixels[index] != candidate_pixels[index]:
            return (
                f"segment={candidate.segment_key} mismatch at pixel[{index}] "
                f"referenceTick={reference.tick} candidateTick={candidate.tick} "
                f"referenceValue={reference_pixels[index]} candidateValue={candidate_pixels[index]} "
                f"referenceLine={reference.line_number} candidateLine={candidate.line_number}"
            )

    return (
        f"segment={candidate.segment_key} mismatch in pixel payload length/content "
        f"referenceTick={reference.tick} candidateTick={candidate.tick} "
        f"referencePixelValues={len(reference_pixels)} candidatePixelValues={len(candidate_pixels)} "
        f"referenceLine={reference.line_number} candidateLine={candidate.line_number}"
    )


def validate_records(records: list[RenderRecord], selected_segments: set[str], show_matching_summary: bool) -> int:
    filtered_records = [record for record in records if not selected_segments or record.segment_key in selected_segments]

    if not filtered_records:
        if selected_segments:
            print(f"No render records found for requested segments: {', '.join(sorted(selected_segments))}", file=sys.stderr)
            return 2

        print("No traced render segment records found.", file=sys.stderr)
        return 2

    exit_code = 0
    seen_segments: set[str] = set()

    for record in filtered_records:
        if record.segment_key in seen_segments:
            continue

        segment_records = [candidate for candidate in filtered_records if candidate.segment_key == record.segment_key]
        seen_segments.add(record.segment_key)
        reference = segment_records[0]

        for candidate in segment_records[1:]:
            if candidate.pixel_count != reference.pixel_count:
                print(
                    f"segment={candidate.segment_key} pixelCount changed "
                    f"referenceTick={reference.tick} candidateTick={candidate.tick} "
                    f"referencePixelCount={reference.pixel_count} candidatePixelCount={candidate.pixel_count} "
                    f"referenceLine={reference.line_number} candidateLine={candidate.line_number}",
                    file=sys.stderr,
                )
                exit_code = 1
                break

            if candidate.pixels_text != reference.pixels_text:
                print(build_mismatch_message(reference, candidate), file=sys.stderr)
                exit_code = 1
                break
        else:
            if show_matching_summary:
                print(
                    f"segment={record.segment_key} renders={len(segment_records)} pixelCount={reference.pixel_count} status=consistent"
                )

    if exit_code == 0:
        print(f"All checked render segment pixel payloads matched across {len(filtered_records)} render records.")

    return exit_code


def main() -> int:
    args = parse_args()
    log_path = Path(args.log_path)

    if not log_path.is_file():
        print(f"Log file not found: {log_path}", file=sys.stderr)
        return 2

    records = load_render_records(log_path)
    return validate_records(records, set(args.segments), args.show_matching_summary)


if __name__ == "__main__":
    raise SystemExit(main())