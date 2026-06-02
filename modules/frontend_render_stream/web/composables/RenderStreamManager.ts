import RenderStreamConnection, { type RenderStreamConnectionOptions } from './RenderStreamConnection';
import { RenderStreamBuffer } from './RenderStreamBuffer';
import {
    type RenderStreamSnapshot,
    type RenderStreamSnapshotBatch,
    type SegmentSnapshot as RenderStreamSegment,
} from './SegmentSnapshot';

function arraysEqual(left: Uint8Array, right: Uint8Array)
{
    if (left.byteLength !== right.byteLength)
    {
        return false;
    }

    for (let index = 0; index < left.byteLength; index += 1)
    {
        if (left[index] !== right[index])
        {
            return false;
        }
    }

    return true;
}

function segmentsEqual(leftSegment: RenderStreamSegment, rightSegment: RenderStreamSegment)
{
    if (leftSegment.segmentKey !== rightSegment.segmentKey ||
        leftSegment.enabled !== rightSegment.enabled ||
        leftSegment.sequence !== rightSegment.sequence)
    {
        return false;
    }

    return arraysEqual(leftSegment.pixels, rightSegment.pixels);
}

export interface RenderStreamManagerOptions
{
    connectionOptions?: RenderStreamConnectionOptions;
    bufferTickMs?: number;
    debug?: boolean;
}

export class RenderStreamManager
{
    private connection: RenderStreamConnection;
    private buffer: RenderStreamBuffer;
    private segmentsMap: Map<string, RenderStreamSegment> = new Map();

    // Events / callbacks
    public onConnected?: () => void;
    public onDisconnected?: () => void;
    public onSegmentAdded?: (segment: RenderStreamSegment) => void;
    public onSegmentRemoved?: (segmentKey: string) => void;
    public onSegmentUpdated?: (segment: RenderStreamSegment) => void;

    constructor(options: RenderStreamManagerOptions = {})
    {
        this.connection = new RenderStreamConnection(options.connectionOptions ?? {});
        this.buffer = new RenderStreamBuffer(options.bufferTickMs ?? 16);

        this.connection.onConnected = () => {
            if (this.onConnected) { this.onConnected(); }
            this.buffer.start();
        };

        this.connection.onDisconnected = () => {
            if (this.onDisconnected) { this.onDisconnected(); }
            this.buffer.stop();
        };

        this.connection.onSnapshotBatchReceived = (batch: RenderStreamSnapshotBatch) => {
            // buffer receives individual snapshots and emits them at tick rate
            this.buffer.addBatch(batch.snapshots);
        };

        this.buffer.onSnapshotReceived = (snapshot: RenderStreamSnapshot) => {
            this.handleSnapshot(snapshot);
        };
    }

    private handleSnapshot(snapshot: RenderStreamSnapshot)
    {
        const incoming = snapshot.segments;
        const current = this.segmentsMap;

        const added: RenderStreamSegment[] = [];
        const removed: string[] = [];
        const updated: RenderStreamSegment[] = [];

        for (const [key, seg] of incoming)
        {
            const cur = current.get(key);
            if (!cur)
            {
                added.push(seg);
            }
            else if (!segmentsEqual(cur, seg))
            {
                updated.push(seg);
            }
        }

        for (const key of current.keys())
        {
            if (!incoming.has(key))
            {
                removed.push(key);
            }
        }

        if (added.length === 0 && removed.length === 0 && updated.length === 0)
        {
            return;
        }

        // Replace current map with incoming to keep canonical reference
        this.segmentsMap = new Map(incoming);

        for (const seg of added)
        {
            if (this.onSegmentAdded) { this.onSegmentAdded(seg); }
        }

        for (const key of removed)
        {
            if (this.onSegmentRemoved) { this.onSegmentRemoved(key); }
        }

        for (const seg of updated)
        {
            if (this.onSegmentUpdated) { this.onSegmentUpdated(seg); }
        }
    }

    public connect()
    {
        this.connection.connect();
    }

    public disconnect(permanent = true)
    {
        this.connection.disconnect(permanent);
    }

    public reconnect()
    {
        this.connection.reconnect();
    }

    public get segments(): ReadonlyMap<string, RenderStreamSegment>
    {
        return this.segmentsMap;
    }
}

export default RenderStreamManager;
