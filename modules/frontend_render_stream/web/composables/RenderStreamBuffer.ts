import {
    parseRenderStreamSnapshot,
    type RenderStreamSnapshot,
    type RenderStreamSnapshotBatch,
    type SegmentSnapshot as RenderStreamSegment,
} from './SegmentSnapshot';

export class RenderStreamBuffer {
    private timerHandle: number | null = null;
    private snapshots: RenderStreamSnapshot[] = [];

    // Callback invoked when a snapshot is emitted from the buffer.
    public onSnapshotReceived?: (snapshot: RenderStreamSnapshot) => void;

    constructor(public readonly tickPeriodMs: number) {
    }

    start() {
        if (this.timerHandle !== null) {
            return;
        }
        this.timerHandle = window.setInterval(() => {
            const snapshot = this.snapshots.shift() || null;
            if (snapshot) {
                if (this.onSnapshotReceived) {
                    try {
                        this.onSnapshotReceived(snapshot);
                    }
                    catch (err) {
                        // swallow handler errors to avoid stopping the timer
                        // eslint-disable-next-line no-console
                        console.error('RenderStreamBuffer.onSnapshotReceived handler threw', err);
                    }
                }
            }
        }, this.tickPeriodMs);

    }
    stop() {
        if (this.timerHandle !== null) {
            clearInterval(this.timerHandle);
            this.timerHandle = null;
        }
    }

    addBatch(batch: RenderStreamSnapshot[]): void {
        this.snapshots.push(...batch);
        this.snapshots.sort((a, b) => a.sequence - b.sequence);
    }

}
