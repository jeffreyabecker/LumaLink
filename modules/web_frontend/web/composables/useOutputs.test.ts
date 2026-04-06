import { afterEach, describe, expect, it, vi } from 'vitest';

import type {
    HardwareSnapshotResponse,
    OutputCapabilitiesResponse,
    OutputsResponse,
} from '@src/api/generated-client';

import { useOutputs } from './useOutputs';

const apiMock = {
    getRenderingOutputs: vi.fn<() => Promise<OutputsResponse>>(),
    getRenderingOutputCapabilities: vi.fn<() => Promise<OutputCapabilitiesResponse>>(),
    getSystemHardware: vi.fn<() => Promise<HardwareSnapshotResponse>>(),
    addRenderingOutput: vi.fn(),
    removeRenderingOutput: vi.fn(),
};

vi.mock('@src/composables/useApiClient', () => ({
    useApiClient: vi.fn(async () => apiMock),
}));

function createOutputsResponse(outputs: OutputsResponse['outputs'] = [])
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        outputs,
    } satisfies OutputsResponse;
}

function createCapabilitiesResponse(types: Array<string> = ['debug-only'])
{
    return {
        schemaVersion: 1,
        capabilityVersion: 1,
        capabilities: types.map((type) => ({
            type,
            description: `${type} output`,
            configSchema: {
                type: 'object',
                properties: {
                    config: {
                        type: 'object',
                        properties: {
                            pin: {
                                type: 'integer',
                                title: 'Pin',
                                minimum: 0,
                            },
                        },
                    },
                },
            },
            resourceHints: [],
        })),
    } satisfies OutputCapabilitiesResponse;
}

function createHardwareResponse(): HardwareSnapshotResponse
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        resourcePools: [],
        allocations: [],
    };
}

afterEach(() => {
    vi.clearAllMocks();
});

describe('useOutputs', () => {
    it('loads outputs and hydrates ready state', async () => {
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse([
            {
                outputKey: 'out0',
                title: 'Main strip',
                type: 'debug-only',
                length: 24,
                config: { pin: 2 },
            },
        ]));
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse());
        apiMock.getSystemHardware.mockResolvedValue(createHardwareResponse());

        const store = useOutputs();
        await store.load();

        expect(store.status.value).toBe('ready');
        expect(store.outputs.value).toHaveLength(1);
        expect(store.outputs.value[0]?.title).toBe('Main strip');
        expect(store.capabilities.value).toHaveLength(1);
    });

    it('starts and discards a create draft', async () => {
        apiMock.getRenderingOutputs.mockResolvedValue(createOutputsResponse());
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse(['debug-only', 'ws2812']));
        apiMock.getSystemHardware.mockResolvedValue(createHardwareResponse());

        const store = useOutputs();
        await store.load();
        store.startCreate();

        expect(store.draftMode.value).toBe('create');
        expect(store.draft.value?.type).toBe('debug-only');

        store.patchDraft({
            outputKey: 'draft0',
            title: 'Draft output',
            config: { pin: 7 },
        });
        store.discard();

        expect(store.selectedKey.value).toBeNull();
        expect(store.draft.value).toBeNull();
        expect(store.draftMode.value).toBeNull();
    });

    it('saves a draft, reloads the list, and reselects the saved output', async () => {
        apiMock.getRenderingOutputs
            .mockResolvedValueOnce(createOutputsResponse())
            .mockResolvedValueOnce(createOutputsResponse([
                {
                    outputKey: 'out1',
                    title: 'Desk strip',
                    type: 'debug-only',
                    length: 60,
                    config: { pin: 12 },
                },
            ]));
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse());
        apiMock.getSystemHardware.mockResolvedValue(createHardwareResponse());
        apiMock.addRenderingOutput.mockResolvedValue({ schemaVersion: 1, stateVersion: 2 });

        const store = useOutputs();
        await store.load();
        store.startCreate();
        store.patchDraft({
            outputKey: 'out1',
            title: 'Desk strip',
            length: 60,
            config: { pin: 12 },
        });

        await store.save();

        expect(apiMock.addRenderingOutput).toHaveBeenCalledWith({
            output: {
                outputKey: 'out1',
                title: 'Desk strip',
                type: 'debug-only',
                length: 60,
                config: { pin: 12 },
            },
        });
        expect(store.selectedKey.value).toBe('out1');
        expect(store.draftMode.value).toBe('edit');
        expect(store.draft.value?.title).toBe('Desk strip');
    });

    it('removes the selected output and clears the editor state', async () => {
        apiMock.getRenderingOutputs
            .mockResolvedValueOnce(createOutputsResponse([
                {
                    outputKey: 'out0',
                    title: 'Main strip',
                    type: 'debug-only',
                    length: 24,
                    config: { pin: 2 },
                },
            ]))
            .mockResolvedValueOnce(createOutputsResponse());
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse());
        apiMock.getSystemHardware.mockResolvedValue(createHardwareResponse());
        apiMock.removeRenderingOutput.mockResolvedValue({ schemaVersion: 1, stateVersion: 2 });

        const store = useOutputs();
        await store.load();
        store.select('out0');

        await store.remove('out0');

        expect(apiMock.removeRenderingOutput).toHaveBeenCalledWith({ outputKey: 'out0' });
        expect(store.selectedKey.value).toBeNull();
        expect(store.draft.value).toBeNull();
        expect(store.draftMode.value).toBeNull();
    });
});