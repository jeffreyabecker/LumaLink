# Native Render Simulator

The native render simulator is a host-side harness built into the existing native PlatformIO binary. It simulates a single memory-backed `PicoLED::RenderSegmentState` without instantiating outputs, queues, or the wider render pipeline.

For a curated set of suggested regression runs and palette/effect coverage, see `docs/usage/native-render-simulator-matrix.md`.

## Purpose

- Accept a JSON config that describes one simulated pixel view.
- Build a runtime palette and effect-stage chain from the existing built-in catalogs.
- Advance the segment over simulated timestamps using each effect's returned frame delay.
- Write a line-based output file with a header in the form `T:<duration>,O:<channel info>,N:<count of rows>` and one rendered frame per row.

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

Each rendered row is written as:

```text
<timestampMs>:<hex encoded pixels>
```

The hex payload is channel-packed per pixel using the selected `outputFormat`. For example, `RGBCW16` writes each pixel as `RRRRGGGGBBBBCCCCWWWW`, while `RGB8` writes each pixel as `RRGGBB`.