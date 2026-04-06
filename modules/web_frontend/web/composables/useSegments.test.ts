import { afterEach, describe, expect, it, vi } from 'vitest';

import type {
    OutputsResponse,
    SegmentsOverviewResponse,
} from '@src/api/generated-client';

import { getSegmentRunOverlapError, useSegments } from './useSegments';

const apiMock = {
    getRenderingSegmentsOverview: vi.fn<() => Promise<SegmentsOverviewResponse>>(),
    getRenderingOutputs: vi.fn<() => Promise<OutputsResponse>>(),
    addRenderingSegmentDefinition: vi.fn(),
    removeRenderingSegmentDefinition: vi.fn(),
    upsertRenderingSegmentState: vi.fn(),
    removeRenderingSegmentState: vi.fn(),
    applyRenderingDraft: vi.fn(),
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

    it('loads segments and outputs', async () => {
        apiMock.getRenderingSegmentsOverview.mockResolvedValue(createSegmentsResponse([
            {
                segment: {
                    segmentKey: 'seg0',
                    title: 'Main segment',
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

        expect(store.draft.value?.showOnHome).toBe(true);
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
        expect(store.draft.value?.showOnHome).toBe(false);

        store.discard();

        expect(store.selectedKey.value).toBeNull();
        expect(store.draft.value).toBeNull();
    });

    it('saves a segment definition draft and creates segment state when show-on-home is enabled', async () => {
        apiMock.getRenderingSegmentsOverview
            .mockResolvedValueOnce(createSegmentsResponse())
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg1',
                        title: 'Desk segment',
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
            runs: [{ outputKey: 'out0', pixelStart: 10, pixelLength: 40 }],
            showOnHome: true,
        });

        await store.save();

        expect(apiMock.addRenderingSegmentDefinition).toHaveBeenCalledWith({
            segment: {
                segmentKey: 'seg1',
                title: 'Desk segment',
                runs: [{ outputKey: 'out0', pixelStart: 10, pixelLength: 40 }],
            },
        });
        expect(apiMock.upsertRenderingSegmentState).toHaveBeenCalledWith({ segmentKey: 'seg1' });
        expect(apiMock.removeRenderingSegmentState).not.toHaveBeenCalled();
        expect(apiMock.applyRenderingDraft).toHaveBeenCalledTimes(1);
        expect(store.draftMode.value).toBe('edit');
    });

    it('removes segment state when show-on-home is disabled', async () => {
        apiMock.getRenderingSegmentsOverview
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg0',
                        title: 'Main segment',
                        runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 32 }],
                    },
                    active: true,
                },
            ]))
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg0',
                        title: 'Main segment',
                        runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 32 }],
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
        store.select('seg0');
        store.patchDraft({ showOnHome: false });

        await store.save();

        expect(apiMock.removeRenderingSegmentState).toHaveBeenCalledWith({ segmentKey: 'seg0' });
        expect(apiMock.applyRenderingDraft).toHaveBeenCalledTimes(1);
    });

    it('removes the selected segment and clears the editor state', async () => {
        apiMock.getRenderingSegmentsOverview
            .mockResolvedValueOnce(createSegmentsResponse([
                {
                    segment: {
                        segmentKey: 'seg0',
                        title: 'Main segment',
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
            showOnHome: false,
        });

        await expect(store.save()).rejects.toThrow('Runs on out0 cannot overlap within the same segment.');
        expect(apiMock.addRenderingSegmentDefinition).not.toHaveBeenCalled();
    });
});