import { mount } from '@vue/test-utils';
import { ref } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';

import type { HardwareSnapshot, OutputCapability, OutputRecord } from '../../../modules/web_frontend/web/composables/useOutputs';

const outputsStateMock = {
    outputs: ref<Array<OutputRecord>>([
        {
            outputKey: 'out0',
            title: 'Main strip',
            type: 'debug-only',
            length: 24,
            enabled: true,
            config: { pin: 2 },
        },
    ]),
    capabilities: ref<Array<OutputCapability>>([
        {
            type: 'debug-only',
            description: 'Debug-only output',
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
                            enabled: {
                                type: 'boolean',
                                title: 'Enabled',
                            },
                        },
                    },
                },
            },
            resourceHints: [],
        },
    ]),
    hardware: ref<HardwareSnapshot | null>({
        resourcePools: [],
        allocations: [],
    }),
    status: ref<'loading' | 'ready' | 'error'>('ready'),
    error: ref<string | null>(null),
    selectedKey: ref<string | null>('out0'),
    selectedOutput: ref<OutputRecord | null>({
        outputKey: 'out0',
        title: 'Main strip',
        type: 'debug-only',
        length: 24,
        enabled: true,
        config: { pin: 2 },
    }),
    draft: ref<OutputRecord | null>({
        outputKey: 'out0',
        title: 'Main strip',
        type: 'debug-only',
        length: 24,
        enabled: true,
        config: { pin: 2, enabled: true },
    }),
    draftMode: ref<'create' | 'edit' | null>('edit'),
    load: vi.fn(async () => undefined),
    save: vi.fn(async () => undefined),
    remove: vi.fn(async () => undefined),
    select: vi.fn(),
    startCreate: vi.fn(),
    discard: vi.fn(),
    patchDraft: vi.fn(),
};

vi.mock('../../../modules/web_frontend/web/composables/useOutputs', async (importOriginal) => {
    const actual = await importOriginal<typeof import('../../../modules/web_frontend/web/composables/useOutputs')>();
    return {
        ...actual,
        useOutputs: () => outputsStateMock,
    };
});

import OutputEditor from '../../../modules/web_frontend/web/pages/OutputsPage/OutputEditor.vue';
import OutputList from '../../../modules/web_frontend/web/pages/OutputsPage/OutputList.vue';
import OutputsPage from '../../../modules/web_frontend/web/pages/OutputsPage.vue';

afterEach(() => {
    vi.clearAllMocks();
});

describe('OutputList', () => {
    it('renders outputs and emits select/create', async () => {
        const wrapper = mount(OutputList, {
            props: {
                outputs: outputsStateMock.outputs.value,
                selectedKey: 'out0',
                capabilities: outputsStateMock.capabilities.value,
                hardware: outputsStateMock.hardware.value,
            },
        });

        expect(wrapper.text()).toContain('Main strip');
        expect(wrapper.text()).toContain('debug-only · 24 px');
        expect(wrapper.findAll('svg')).toHaveLength(1);

        await wrapper.get('.output-card').trigger('click');
        await wrapper.get('.output-list-create').trigger('click');

        expect(wrapper.emitted('select')).toEqual([['out0']]);
        expect(wrapper.emitted('create')).toHaveLength(1);
    });
});

describe('OutputEditor', () => {
    it('renders draft fields and emits patch/save/delete/discard events', async () => {
        const wrapper = mount(OutputEditor, {
            props: {
                draft: outputsStateMock.draft.value!,
                mode: 'edit',
                capabilities: outputsStateMock.capabilities.value,
                hardware: outputsStateMock.hardware.value,
            },
        });

        expect(wrapper.text()).toContain('Main strip');
        expect(wrapper.text()).toContain('Delete');
        expect(wrapper.findAll('svg')).toHaveLength(3);

        await wrapper.findAll('input[type="text"]')[0]!.setValue('Desk strip');
        await wrapper.find('input[type="number"]')!.setValue('12');
        await wrapper.get('.editor-action-primary').trigger('click');
        await wrapper.get('.editor-action-danger').trigger('click');
        await wrapper.findAll('.editor-action')[1]!.trigger('click');

        expect(wrapper.emitted('patch')?.[0]).toEqual([{ title: 'Desk strip' }]);
        expect(wrapper.emitted('patch')?.[1]).toEqual([{ length: 12 }]);
        expect(wrapper.emitted('save')).toHaveLength(1);
        expect(wrapper.emitted('delete')).toHaveLength(1);
        expect(wrapper.emitted('discard')).toHaveLength(1);
    });
});

describe('OutputsPage', () => {
    it('loads on mount and wires list/editor events to the outputs composable', async () => {
        const wrapper = mount(OutputsPage);

        expect(outputsStateMock.load).toHaveBeenCalledTimes(1);
        expect(wrapper.text()).toContain('Outputs');

        await wrapper.get('.output-card').trigger('click');
        await wrapper.get('.editor-action-primary').trigger('click');

        expect(outputsStateMock.select).toHaveBeenCalledWith('out0');
        expect(outputsStateMock.save).toHaveBeenCalledTimes(1);
    });
});