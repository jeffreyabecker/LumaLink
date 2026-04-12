import { afterEach, describe, expect, it, vi } from 'vitest';

import { useOutputs, type OutputCapability } from './useOutputs';

const apiMock = {
    getRenderingOutputs: vi.fn<() => Promise<Array<Record<string, unknown>>>>(),
    getRenderingOutputCapabilities: vi.fn<() => Promise<unknown>>(),
    getHardwareSnapshot: vi.fn<() => Promise<{ resourcePools: Array<unknown>; allocations: Array<unknown> }>>(),
    addRenderingOutput: vi.fn(),
    removeRenderingOutput: vi.fn(),
};

vi.mock('@src/composables/useApiClient', () => ({
    useApiClient: vi.fn(async () => apiMock),
}));

function createOutputsResponse(outputs: Array<Record<string, unknown>> = [])
{
    return outputs;
}

function createCapabilitiesResponse(types: Array<string> = ['debug-only'])
{
    return {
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
    } satisfies { capabilities: Array<OutputCapability> };
}

function createHardwareResponse()
{
    return {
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
                key: 'out0',
                info: {
                    title: 'Main strip',
                    enabled: true,
                    type: 'debug-only',
                    length: 24,
                },
                variant: { pin: 2 },
            },
        ]));
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse());
        apiMock.getHardwareSnapshot.mockResolvedValue(createHardwareResponse());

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
        apiMock.getHardwareSnapshot.mockResolvedValue(createHardwareResponse());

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
                    key: 'out1',
                    info: {
                        title: 'Desk strip',
                        enabled: true,
                        type: 'debug-only',
                        length: 60,
                    },
                    variant: { pin: 12 },
                },
            ]));
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse());
            apiMock.getHardwareSnapshot.mockResolvedValue(createHardwareResponse());
            apiMock.addRenderingOutput.mockResolvedValue('updated');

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
            key: 'out1',
            info: {
                title: 'Desk strip',
                enabled: true,
                type: 'debug-only',
                length: 60,
            },
            variant: { pin: 12 },
        });
        expect(store.selectedKey.value).toBe('out1');
        expect(store.draftMode.value).toBe('edit');
        expect(store.draft.value?.title).toBe('Desk strip');
    });

    it('removes the selected output and clears the editor state', async () => {
        apiMock.getRenderingOutputs
            .mockResolvedValueOnce(createOutputsResponse([
                {
                    key: 'out0',
                    info: {
                        title: 'Main strip',
                        enabled: true,
                        type: 'debug-only',
                        length: 24,
                    },
                    variant: { pin: 2 },
                },
            ]))
            .mockResolvedValueOnce(createOutputsResponse());
        apiMock.getRenderingOutputCapabilities.mockResolvedValue(createCapabilitiesResponse());
        apiMock.getHardwareSnapshot.mockResolvedValue(createHardwareResponse());
        apiMock.removeRenderingOutput.mockResolvedValue('deleted');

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