import { afterEach, describe, expect, it, vi } from 'vitest';

import type {
    OutputsResponse,
    SegmentsOverviewResponse,
} from '@src/api/generated-client';

import { getSegmentRunBoundsError, getSegmentRunOverlapError, useSegments } from './useSegments';

const apiMock = {
    getRenderingSegmentsOverview: vi.fn<() => Promise<SegmentsOverviewResponse>>(),
    getRenderingOutputs: vi.fn<() => Promise<OutputsResponse>>(),
    addRenderingSegmentDefinition: vi.fn(),
    removeRenderingSegmentDefinition: vi.fn(),
    setRenderingSegmentEnabled: vi.fn(),
};

vi.mock('@src/composables/useApiClient', () => ({
    useApiClient: vi.fn(async () => apiMock),
}));

function createSegmentsResponse(segments: SegmentsOverviewResponse['segments'] = [])
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        segments,
    } satisfies SegmentsOverviewResponse;
}

function createOutputsResponse(outputs: OutputsResponse['outputs'] = [])
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        outputs,
    } satisfies OutputsResponse;
}

afterEach(() => {
    vi.clearAllMocks();
});

describe('useSegments', () => {
    it('detects overlapping runs on the same output', () => {
        expect(getSegmentRunOverlapError([
            { outputKey: 'out0', pixelStart: 0, pixelLength: 10 },
            { outputKey: 'out0', pixelStart: 8, pixelLength: 6 },
        ])).toBe('Runs on out0 cannot overlap within the same segment.');

        expect(getSegmentRunOverlapError([
            { outputKey: 'out0', pixelStart: 0, pixelLength: 10 },
            { outputKey: 'out0', pixelStart: 10, pixelLength: 6 },
            { outputKey: 'out1', pixelStart: 4, pixelLength: 6 },
        ])).toBeNull();
    });

    it('detects runs that exceed their output bounds', () => {
        expect(getSegmentRunBoundsError([
            { outputKey: 'out0', pixelStart: 0, pixelLength: 10 },
        ], [
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 8,
                config: {},
            },
        ])).toBe('Run on out0 exceeds output length (8 px).');

        expect(getSegmentRunBoundsError([
            { outputKey: 'out0', pixelStart: 2, pixelLength: 6 },
        ], [
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 8,
                config: {},
            },
        ])).toBeNull();
    });

    it('loads segments and outputs', async () => {
        apiMock.getRenderingSegmentsOverview.mockResolvedValue(createSegmentsResponse([
            {
                segment: {
                    segmentKey: 'seg0',
                    title: 'Main segment',
                    curated: true,
                    runs: [
                        {
                            outputKey: 'out0',
                            pixelStart: 0,
                            pixelLength: 32,
                        },
                    ],
                },
                active: true,
            },
        ]));
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 64,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();

        expect(store.status.value).toBe('ready');
        expect(store.segments.value).toHaveLength(1);
        expect(store.outputs.value).toHaveLength(1);
        expect(store.draft.value).toBeNull();

        store.select('seg0');

        expect(store.draft.value?.segmentKey).toBe('seg0');
        expect(store.draft.value?.curated).toBe(true);
    });

    it('starts and discards a create draft', async () => {
        apiMock.getRenderingSegmentsOverview.mockResolvedValue(createSegmentsResponse());
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 64,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();
        store.startCreate();

        expect(store.draftMode.value).toBe('create');
        expect(store.draft.value?.runs[0]?.outputKey).toBe('out0');
        expect(store.draft.value?.title).toBe('');
        expect(store.draft.value?.curated).toBe(false);

        store.discard();

        expect(store.selectedKey.value).toBeNull();
        expect(store.draft.value).toBeNull();
    });

    it('saves a segment definition draft without mutating runtime render state', async () => {
        apiMock.getRenderingSegmentsOverview
            .mockResolvedValueOnce(createSegmentsResponse())
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg1',
                        title: 'Desk segment',
                        curated: true,
                        runs: [
                            {
                                outputKey: 'out0',
                                pixelStart: 10,
                                pixelLength: 40,
                            },
                        ],
                    },
                    active: false,
                },
            ]));
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 64,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();
        store.startCreate();
        store.patchDraft({
            segmentKey: 'seg1',
            title: 'Desk segment',
            curated: true,
            runs: [{ outputKey: 'out0', pixelStart: 10, pixelLength: 40 }],
        });

        await store.save();

        expect(apiMock.addRenderingSegmentDefinition).toHaveBeenCalledWith({
            segment: {
                segmentKey: 'seg1',
                title: 'Desk segment',
                curated: true,
                runs: [{ outputKey: 'out0', pixelStart: 10, pixelLength: 40 }],
            },
        });
        expect(store.draftMode.value).toBe('edit');
    });

    it('removes the selected segment and clears the editor state', async () => {
        apiMock.getRenderingSegmentsOverview
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg0',
                        title: 'Main segment',
                        curated: false,
                        runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 32 }],
                    },
                    active: false,
                },
            ]))
            .mockResolvedValueOnce(createSegmentsResponse());
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 64,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();
        store.select('seg0');

        await store.remove('seg0');

        expect(apiMock.removeRenderingSegmentDefinition).toHaveBeenCalledWith({ segmentKey: 'seg0' });
        expect(store.selectedKey.value).toBeNull();
        expect(store.draft.value).toBeNull();
    });

    it('rejects segment saves with overlapping runs on the same output', async () => {
        apiMock.getRenderingSegmentsOverview.mockResolvedValue(createSegmentsResponse());
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 64,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();
        store.startCreate();
        store.patchDraft({
            segmentKey: 'seg1',
            title: 'Desk segment',
            runs: [
                { outputKey: 'out0', pixelStart: 0, pixelLength: 8 },
                { outputKey: 'out0', pixelStart: 4, pixelLength: 8 },
            ],
        });

        await expect(store.save()).rejects.toThrow('Runs on out0 cannot overlap within the same segment.');
        expect(apiMock.addRenderingSegmentDefinition).not.toHaveBeenCalled();
    });

    it('rejects segment saves that exceed output bounds', async () => {
        apiMock.getRenderingSegmentsOverview.mockResolvedValue(createSegmentsResponse());
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 5,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();
        store.startCreate();
        store.patchDraft({
            segmentKey: 'seg1',
            title: 'Desk segment',
            runs: [
                { outputKey: 'out0', pixelStart: 0, pixelLength: 600 },
            ],
        });

        await expect(store.save()).rejects.toThrow('Run on out0 exceeds output length (5 px).');
        expect(apiMock.addRenderingSegmentDefinition).not.toHaveBeenCalled();
    });

    it('toggles committed segment activation through the lightweight enabled endpoint', async () => {
        apiMock.getRenderingSegmentsOverview
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg0',
                        title: 'Main segment',
                        curated: true,
                        runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 32 }],
                    },
                    active: false,
                },
            ]))
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg0',
                        title: 'Main segment',
                        curated: true,
                        runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 32 }],
                    },
                    active: true,
                },
            ]));
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main output',
                type: 'debug-only',
                length: 64,
                config: {},
            },
        ]));

        const store = useSegments();
        await store.load();
        await store.setActive('seg0', true);

        expect(apiMock.setRenderingSegmentEnabled).toHaveBeenCalledWith({ segmentKey: 'seg0', enabled: true });
        expect(store.segments.value[0]?.active).toBe(true);
    });
});