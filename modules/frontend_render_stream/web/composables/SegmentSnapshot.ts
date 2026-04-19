import { decode } from '@src/vendor/msgpack';

export interface SegmentSnapshot
{
	segmentKey: string;
	enabled: boolean;
	sequence: number;
	pixels: Uint8Array;
}

export interface RenderStreamSnapshot
{
	type: string;
	sequence: number;
	segments: Map<string, SegmentSnapshot>;
}

function isRecord(value: unknown): value is Record<string, unknown>
{
	return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function toNumber(value: unknown)
{
	const parsed = typeof value === 'number' ? value : Number(value);
	return Number.isFinite(parsed) ? parsed : null;
}

function toUint8Array(value: unknown)
{
	if (value instanceof Uint8Array)
	{
		return value;
	}

	if (value instanceof ArrayBuffer)
	{
		return new Uint8Array(value);
	}

	if (Array.isArray(value) && value.every((entry) => typeof entry === 'number'))
	{
		return Uint8Array.from(value);
	}

	return null;
}

export function parseSegmentSnapshot(segmentKey: string, value: unknown): SegmentSnapshot | null
{
	if (!segmentKey || !isRecord(value))
	{
		return null;
	}

	const sequence = toNumber(value.sequence);
	const pixels = toUint8Array(value.pixels);
	if (sequence === null || pixels === null)
	{
		return null;
	}

	return {
		segmentKey,
		enabled: typeof value.enabled === 'boolean' ? value.enabled : true,
		sequence,
		pixels,
	};
}

export function parseSegmentSnapshotMap(value: unknown): Map<string, SegmentSnapshot>
{
	if (!isRecord(value))
	{
		return new Map<string, SegmentSnapshot>();
	}

	const segments = new Map<string, SegmentSnapshot>();
	for (const [segmentKey, segmentValue] of Object.entries(value))
	{
		const segment = parseSegmentSnapshot(segmentKey, segmentValue);
		if (segment !== null)
		{
			segments.set(segmentKey, segment);
		}
	}

	return segments;
}

export function parseRenderStreamSnapshot(payload: Uint8Array): RenderStreamSnapshot | null
{
	let decoded: unknown;
	try
	{
		decoded = decode(payload);
	}
	catch
	{
		return null;
	}

	if (!isRecord(decoded))
	{
		return null;
	}

	const type = typeof decoded.type === 'string' ? decoded.type : null;
	const sequence = toNumber(decoded.sequence);
	if (type !== 'render.snapshot' || sequence === null)
	{
		return null;
	}

	return {
		type,
		sequence,
		segments: parseSegmentSnapshotMap(decoded.segments),
	};
}
