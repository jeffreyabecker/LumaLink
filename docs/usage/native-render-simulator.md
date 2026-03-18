# Native Render Simulator

The native render simulator is a host-side harness built into the existing native PlatformIO binary. It simulates a single memory-backed `PicoLED::RenderSegmentState` without instantiating outputs, queues, or the wider render pipeline.

For a curated set of suggested regression runs and palette/effect coverage, see `docs/usage/native-render-simulator-matrix.md`.

## Purpose

- Accept a JSON config that describes one simulated pixel view.
- Build a runtime palette and effect-stage chain from the existing built-in catalogs.
- Advance the segment over simulated timestamps using each effect's returned frame delay.
- Write a binary output file that contains one fixed file header followed by one fixed-size frame record per rendered frame.

## Build And Run

Build the existing native binary:

```powershell
pio run -e native
```

Run the simulator:

```powershell
.pio\build\native\program.exe simulate tools\native_render_simulator\example-fill.json .\sim-output.txt
```

If no output path is supplied, the simulator derives one from the input path by replacing `.json` with `.txt`.

## JSON Contract

Required root fields:

- `pixelCount`: number of pixels in the simulated `PixelView`.
- `durationMs`: total simulated time window in milliseconds.
- `outputFormat`: one of `RGB8`, `RGB16`, `RGBW8`, `RGBW16`, `RGBCW8`, `RGBCW16`.

The input file may also be a multi-run document with a top-level `runs` object. Each key under `runs` is the run name, and each value is a normal single-run simulation object.

Palette field:

- `palette` may be a stop string such as `0,000000|1023,FFFFFF`.
- `palette` may also be an object with an `id` key for a built-in palette id such as `lw.temporal-rainbow`.
- When `palette` is an object, every key other than `id` is treated as a palette parameter.
- Inline palette parameter keys may use `_`, `-`, `.`, or spaces; they are normalized to the runtime descriptor ids.

Optional effect fields:

- `effects`: ordered array of effect-stage objects.
- Preferred compact form: each effect entry is an object with exactly one key, where the key is the effect id and the value is that effect's parameter object.
- Inline effect parameter keys may use `_`, `-`, `.`, or spaces; they are normalized to the runtime descriptor ids.
- If `effects` is omitted or empty, the built-in default fill effect is used.

Example:

```json
{
	"pixelCount": 8,
	"durationMs": 100,
	"outputFormat": "RGBCW16",
	"palette": {
		"id": "lw.temporal-rainbow",
		"stop-count": 64,
		"hue_offset": 96
	},
	"effects": [
		{
			"effects.core.default": {
				"phase_time_ms": 256,
				"scale_palette": true,
				"palette_step": 1
			}
		}
	]
}
```

Multi-run example:

```json
{
	"runs": {
		"fill-demo": {
			"pixelCount": 8,
			"durationMs": 100,
			"outputFormat": "RGBCW16",
			"palette": "0,000033|1023,00FFCC",
			"effects": [
				{
					"effects.core.default": {
						"phase_time_ms": 256,
						"scale_palette": true,
						"palette_step": 1
					}
				}
			]
		},
		"rainbow-demo": {
			"pixelCount": 16,
			"durationMs": 250,
			"outputFormat": "RGB8",
			"palette": {
				"id": "lw.temporal-rainbow",
				"stop-count": 64,
				"hue_offset": 96
			},
			"effects": [
				{
					"effects.core.default": {
						"phase_time_ms": 512,
						"scale_palette": true,
						"palette_step": 1
					}
				}
			]
		}
	}
}
```

Output naming:

- Single-run with explicit output path: uses the provided path.
- Single-run without explicit output path: replaces `.json` in the input path with `.txt`.
- Multi-run with explicit output path: appends `-runName` before the extension for each run.
- Multi-run without explicit output path: derives the `.txt` path from the input file, then appends `-runName` before the extension for each run.

## Binary Output Format

The binary artifact is little-endian throughout. Every integer field in the file header, every frame header field, and every `16`-bit channel sample is encoded little-endian.

There is no text header, no JSON wrapper, and no delimiter bytes anywhere in the file. The format is intentionally fixed-layout so a reader can parse it with only the file header and the selected `outputFormat`.

File layout:

1. fixed file header
2. zero or more fixed-size frame records with no padding between records

Important framing rule:

- The file does **not** use a variable-length chunk model.
- The file does **not** prefix the whole file, each frame, or each pixel row with a byte-length field.
- Instead, every frame record has a size that is derived from the file header.
- A reader is expected to compute the frame record size once and then step through the file using that constant stride.

File header layout:

| Offset | Size | Type | Meaning |
| --- | --- | --- | --- |
| `0` | `4` | ASCII bytes | Magic value `PLSR` |
| `4` | `2` | `uint16` LE | Format version, initially `1` |
| `6` | `2` | `uint16` LE | Header size in bytes, initially `32` |
| `8` | `4` | `uint32` LE | Simulated duration in milliseconds |
| `12` | `4` | `uint32` LE | Pixel count per frame |
| `16` | `4` | `uint32` LE | Rendered frame count |
| `20` | `8` | ASCII bytes | `outputFormat`, uppercase, NUL-padded on the right |
| `28` | `1` | `uint8` | Channel count per pixel |
| `29` | `1` | `uint8` | Bytes per channel sample |
| `30` | `2` | reserved | Reserved for future use, write `0` |

The `outputFormat` field is stored as ASCII text such as `RGB8` or `RGBCW16`, followed by NUL bytes until the full `8`-byte slot is filled.

File header invariants:

- The header is always exactly `32` bytes for format version `1`.
- The magic bytes are the literal ASCII sequence `0x50 0x4C 0x53 0x52` (`PLSR`).
- `channelCount` and `bytesPerChannel` must agree with `outputFormat`.
- The reserved bytes at offsets `30..31` must be written as `0x00 0x00` and ignored by readers.

Expected `outputFormat` expansion:

| `outputFormat` | `channelCount` | `bytesPerChannel` | Payload bytes per pixel |
| --- | --- | --- | --- |
| `RGB8` | `3` | `1` | `3` |
| `RGB16` | `3` | `2` | `6` |
| `RGBW8` | `4` | `1` | `4` |
| `RGBW16` | `4` | `2` | `8` |
| `RGBCW8` | `5` | `1` | `5` |
| `RGBCW16` | `5` | `2` | `10` |

Frame record layout:

| Offset within record | Size | Type | Meaning |
| --- | --- | --- | --- |
| `0` | `4` | `uint32` LE | Frame timestamp in milliseconds |
| `4` | variable | packed pixel payload | Pixel data for exactly `pixelCount` pixels |

Frame record invariants:

- Every frame record in a file has exactly the same size.
- There is no per-frame length prefix before the timestamp field.
- There is no trailer, checksum, or terminator byte after the frame payload.
- The first frame record begins immediately at file offset `32`.
- Frame `i` begins at `32 + i * frameRecordSize`.

Frame payload rules:

- No separators or delimiters appear inside the payload.
- Pixels are tightly packed in pixel order from index `0` to `pixelCount - 1`.
- Channels are packed in the same order implied by `outputFormat`.
- `8`-bit formats store one byte per channel sample.
- `16`-bit formats store one unsigned `16`-bit little-endian integer per channel sample.

Channel order by `outputFormat`:

- `RGB8` and `RGB16`: `R`, `G`, `B`
- `RGBW8` and `RGBW16`: `R`, `G`, `B`, `W`
- `RGBCW8` and `RGBCW16`: `R`, `G`, `B`, `C`, `W`

Length and offset calculations:

Per-pixel payload size:

```text
pixelPayloadSize = channelCount * bytesPerChannel
```

Per-frame payload size:

```text
framePayloadSize = pixelCount * pixelPayloadSize
```

Frame record size:

```text
frameRecordSize = 4 + framePayloadSize
```

Whole-file size:

```text
fileSize = headerSize + (frameCount * frameRecordSize)
```

Where for version `1`:

```text
headerSize = 32
frameCount = rendered frame count from file header
```

Frame start offset for frame index `i`:

```text
frameOffset(i) = 32 + (i * frameRecordSize)
```

Pixel start offset within frame `i` for pixel index `p`:

```text
pixelOffset(i, p) = frameOffset(i) + 4 + (p * pixelPayloadSize)
```

Channel start offset within pixel `p` for channel index `c`:

```text
channelOffset(i, p, c) = frameOffset(i) + 4 + (p * pixelPayloadSize) + (c * bytesPerChannel)
```

For example, with `pixelCount=16` and `outputFormat=RGB8`, each frame record is:

```text
pixelPayloadSize = 3 * 1 = 3 bytes
framePayloadSize = 16 * 3 = 48 bytes
frameRecordSize = 4 + 48 = 52 bytes
```

For `outputFormat=RGBCW16`, each frame record is:

```text
pixelPayloadSize = 5 * 2 = 10 bytes
framePayloadSize = pixelCount * 10 bytes
frameRecordSize = 4 + (pixelCount * 10) bytes
```

Concrete `RGBCW16` example with `pixelCount=16`:

```text
pixelPayloadSize = 10 bytes
framePayloadSize = 16 * 10 = 160 bytes
frameRecordSize = 4 + 160 = 164 bytes
fileSize = 32 + (frameCount * 164) bytes
```

Channel sample encoding details:

- For `8`-bit formats, each channel sample is one raw byte in the `0..255` range.
- For `16`-bit formats, each channel sample is one unsigned `16`-bit integer in the `0..65535` range, little-endian.
- Example: a `16`-bit red sample value of `0x1234` is written as bytes `0x34 0x12`.

Decoder procedure:

1. Read exactly `32` bytes for the file header.
2. Verify magic `PLSR`.
3. Read `version`, `headerSize`, `durationMs`, `pixelCount`, `frameCount`, `outputFormat`, `channelCount`, and `bytesPerChannel` as little-endian fields.
4. Derive `pixelPayloadSize`, `framePayloadSize`, and `frameRecordSize`.
5. Optionally verify `actualFileSize == 32 + frameCount * frameRecordSize`.
6. For each frame index `i`, read the `uint32` little-endian timestamp at `frameOffset(i)`.
7. Decode the following `framePayloadSize` bytes as tightly packed pixel data using the channel order implied by `outputFormat`.

Validation checks a reader should apply:

- Reject files whose magic is not `PLSR`.
- Reject files whose `headerSize` is smaller than `32`.
- Reject files whose `outputFormat`, `channelCount`, and `bytesPerChannel` disagree.
- Reject files whose remaining byte count is not an integer multiple of `frameRecordSize`.
- Reject files whose computed frame count from file length does not match the declared `frameCount`.

Equivalent logical view of one frame record:

```text
timestampMs: uint32 little-endian
pixel0.channel0
pixel0.channel1
...
pixelN.channelM
```