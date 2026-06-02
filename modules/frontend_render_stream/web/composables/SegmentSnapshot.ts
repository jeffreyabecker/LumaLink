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
	sequence: number;
	segments: Map<string, SegmentSnapshot>;
}

export interface RenderStreamSnapshotBatch
{
	type: string;
	sequence: number;
	snapshots: RenderStreamSnapshot[];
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

function parseRenderSnapshot(value: unknown): RenderStreamSnapshot | null
{
	if (!isRecord(value))
	{
		return null;
	}

	const sequence = toNumber(value.sequence);
	if (sequence === null)
	{
		return null;
	}

	return {
		sequence,
		segments: parseSegmentSnapshotMap(value.segments),
	};
}

export function parseRenderStreamSnapshot(payload: Uint8Array): RenderStreamSnapshotBatch | null
{
	console.log(
		`payload: ${Array.from(payload)
			.map((byte) => byte.toString(16).padStart(2, '0'))
			.join('')}`
	);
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
	if (type !== 'render.snapshot.batch' || sequence === null || !Array.isArray(decoded.snapshots))
	{
		return null;
	}

	const snapshots = decoded.snapshots
		.map((snapshot) => parseRenderSnapshot(snapshot))
		.filter((snapshot): snapshot is RenderStreamSnapshot => snapshot !== null);

	return {
		type,
		sequence,
		snapshots,
	};
}
