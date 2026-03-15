# A4 - Background Mode Contract

## Objective

Define the shared `background_mode` contract once so effect-family design, registration descriptors, control contracts, and future UI work all use one stable vocabulary.

This document exists because `background_mode` appears across many effect families and should not be redefined inline in each backlog or reference document.

## Scope

- semantic meaning of `background_mode`
- canonical option ids and display names
- relationship between canonical options and smaller per-registration subsets
- guidance for palette-derived background behavior

## Core Meaning

`background_mode` answers one question:

How should the non-foreground portion of an effect be composed when the active family does not fully occupy the segment at full strength?

Examples:

- the unlit region of `blink`
- the trailing or not-yet-filled region of `wipe`
- the retained field behind `scan`, `scanner`, or `twinkle`
- the low-level layer behind warm flicker or showcase families

`background_mode` is intentionally about composition semantics, not about exposing ad hoc secondary color slots.

## Design Rules

1. `background_mode` is a shared enum vocabulary, not a family-specific boolean.
2. Background color must remain palette-aware unless a registration explicitly uses a non-palette solid such as `black` or `white`.
3. Registrations may expose only a subset of the canonical options, but the option ids should still come from this shared vocabulary.
4. Palette-derived options should describe how the background is sampled or transformed, not whether palette selection is bypassed.
5. If a family needs a stable accent-like background role, prefer palette anchors or registration defaults over inventing a separate color slot.

## Canonical Option Set

These are the canonical `background_mode` option ids.

| Option id | Display name | Meaning |
|---|---|---|
| `black` | Black | Background is solid black. |
| `white` | White | Background is solid white. |
| `fill` | Fill | Background samples the active palette across the segment using the family's normal palette-space mapping. |
| `fill_complimentary` | Fill Complimentary | Background samples the active palette across the segment, then inverts each supported channel of that sampled color. |
| `brightest` | Brightest | Background uses the brightest palette stop color. |
| `darkest` | Darkest | Background uses the darkest palette stop color. |
| `average` | Average | Background averages the palette stop colors component-wise. |
| `brightest_complimentary` | Brightest Complimentary | Background inverts the brightest palette stop color. |
| `darkest_complimentary` | Darkest Complimentary | Background inverts the darkest palette stop color. |
| `average_complimentary` | Average Complimentary | Background inverts the component-wise average of the palette stop colors. |

## Registration-Specific Subsets

Most registrations should expose only the smallest subset that produces meaningful visual differences for that family.

Examples:

- a simple blink family may expose only `black` and `fill`
- a chase or twinkle family may expose only `black` and `fill`
- a richer overlay or transition family may expose the broader canonical set

The reduced subset should still reuse the canonical ids above. That keeps control contracts and UI handling stable.

## Shorthand Names In Early Descriptor Sketches

Some early backlog descriptor sketches use shorthand names such as:

- `off`
- `palette_fill`
- `palette_accent`

Those are useful as design shorthand, but they should not become a competing long-term enum vocabulary if the fuller `background_mode` contract is adopted.

Recommended normalization direction:

- `off` -> `black`
- `palette_fill` -> `fill`

`palette_accent` is not a true `background_mode` equivalent to the canonical set above. It describes a palette-role strategy rather than a background fill policy. If a family needs that behavior, prefer one of these approaches:

- lock the family to a fixed palette-role default outside `background_mode`
- expose `background_anchor` or another explicit palette-role control later
- add a new canonical option only if the behavior proves broadly reusable across families

Until that decision is made, descriptor sketches should avoid treating `palette_accent` as interchangeable with the canonical `background_mode` options.

## Palette Participation Guidance

The preferred background behavior order is:

1. palette-derived fill semantics when the family concept benefits from active palette selection
2. neutral solids such as `black` or `white` when contrast or clear empty-space semantics are needed
3. derived palette summaries such as `brightest`, `darkest`, or `average` when the family needs a stable background role without introducing extra color slots

Effects should not quietly hard-code ember, accent, or secondary-color logic into `background_mode` if the same outcome can be expressed through palette generators, anchors, or registration defaults.

## Family-Level Guidance

Typical intended use:

- `blink_gate`: usually `black` or `fill`
- `pulse_mix`: usually `fill`, sometimes `black`
- `wipe_travel`: usually `black` or `fill`
- `scan_bounce`, `theater_crawl`, `chase_runner`, `scanner_trail`, `twinkle_decay`: usually `black` or `fill`
- `flicker_family`: usually `black`, `darkest`, `average`, or a palette-derived warm fill depending on the registration goal

These are defaults, not restrictions. Registrations may expose narrower subsets.

## Contract Implications For UI And Serialization

- UI should treat `background_mode` as one shared option family across effects.
- Serial and REST contracts should preserve the canonical option ids verbatim.
- Registration metadata may expose only the subset relevant to that effect.
- If display strings change later, option ids should remain stable.

## Current Repository Usage

This contract is intended to replace duplicated inline `background_mode` option tables in:

- the effects implementation backlog
- the effects implementation reference

Those documents should reference this note instead of redefining the enum surface locally.