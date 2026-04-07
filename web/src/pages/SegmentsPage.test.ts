import { mount } from '@vue/test-utils';
import { ref } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';

import type { OutputDefinition, SegmentsOverviewItem } from '@src/api/generated-client';

const segmentsStateMock = {
    segments: ref<Array<SegmentsOverviewItem>>([
        {
            segment: {
                segmentKey: 'seg0',
                title: 'Main segment',
                curated: false,
                runs: [
                    {
                        outputKey: 'out0',
                        pixelStart: 0,
                        pixelLength: 24,
                    },
                ],
            },
            active: false,
        },
    ]),
    outputs: ref<Array<OutputDefinition>>([
        {
            outputKey: 'out0',
            title: 'Main output',
            type: 'debug-only',
            length: 64,
            config: {},
        },
    ]),
    status: ref<'loading' | 'ready' | 'error'>('ready'),
    error: ref<string | null>(null),
    selectedKey: ref<string | null>('seg0'),
    selectedSegment: ref<SegmentsOverviewItem | null>(null),
    draft: ref({
        segmentKey: 'seg0',
        title: 'Main segment',
        curated: false,
        runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 24 }],
    }),
    draftMode: ref<'create' | 'edit' | null>('edit'),
    load: vi.fn(async () => undefined),
    save: vi.fn(async () => undefined),
    remove: vi.fn(async () => undefined),
    setActive: vi.fn(async () => undefined),
    select: vi.fn(),
    startCreate: vi.fn(),
    discard: vi.fn(),
    patchDraft: vi.fn(),
};

segmentsStateMock.selectedSegment.value = segmentsStateMock.segments.value[0] ?? null;

vi.mock('../../../modules/web_frontend/web/composables/useSegments', async (importOriginal) => {
    const actual = await importOriginal<typeof import('../../../modules/web_frontend/web/composables/useSegments')>();
    return {
        ...actual,
        useSegments: () => segmentsStateMock,
    };
});

import SegmentEditor from '../../../modules/web_frontend/web/pages/SegmentsPage/SegmentEditor.vue';
import SegmentList from '../../../modules/web_frontend/web/pages/SegmentsPage/SegmentList.vue';
import SegmentsPage from '../../../modules/web_frontend/web/pages/SegmentsPage.vue';

afterEach(() => {
    vi.clearAllMocks();
});

describe('SegmentList', () => {
    it('renders segments and emits select/create', async () => {
        const wrapper = mount(SegmentList, {
            props: {
                segments: segmentsStateMock.segments.value,
                selectedKey: 'seg0',
            },
        });

        expect(wrapper.text()).toContain('Main segment');
        expect(wrapper.text()).toContain('24 px total');

        await wrapper.get('.segment-card').trigger('click');
        await wrapper.get('.segment-list-create').trigger('click');

        expect(wrapper.emitted('select')).toEqual([['seg0']]);
        expect(wrapper.emitted('create')).toHaveLength(1);
    });
});

describe('SegmentEditor', () => {
    it('renders draft fields and emits patch/save/delete/discard events', async () => {
        const wrapper = mount(SegmentEditor, {
            props: {
                draft: segmentsStateMock.draft.value,
                mode: 'edit',
                outputs: segmentsStateMock.outputs.value,
                active: false,
            },
        });

        expect(wrapper.text()).toContain('Main segment');
        expect(wrapper.text()).toContain('Runs');
        expect(wrapper.text()).toContain('Show on home');
        expect(wrapper.text()).toContain('Enabled');

        await wrapper.findAll('input[type="text"]')[0]!.setValue('Desk segment');
        await wrapper.findAll('input[type="checkbox"]')[0]!.setValue(true);
        await wrapper.findAll('input[type="checkbox"]')[1]!.setValue(true);
        await wrapper.findAll('input[type="number"]')[0]!.setValue('4');
        await wrapper.get('.editor-action-primary').trigger('click');
        await wrapper.get('.editor-action-danger').trigger('click');
        await wrapper.findAll('.editor-action')[1]!.trigger('click');

        expect(wrapper.emitted('patch')?.[0]).toEqual([{ title: 'Desk segment' }]);
        expect(wrapper.emitted('patch')?.[1]).toEqual([{ curated: true }]);
        expect(wrapper.emitted('toggleActive')).toEqual([[true]]);
        expect(wrapper.emitted('patch')?.[2]).toEqual([{ runs: [{ outputKey: 'out0', pixelStart: 4, pixelLength: 24 }] }]);
        expect(wrapper.emitted('save')).toHaveLength(1);
        expect(wrapper.emitted('delete')).toHaveLength(1);
        expect(wrapper.emitted('discard')).toHaveLength(1);
    });

    it('shows an overlap error and disables save when runs collide on the same output', async () => {
        const wrapper = mount(SegmentEditor, {
            props: {
                draft: {
                    segmentKey: 'seg0',
                    title: 'Main segment',
                    curated: false,
                    runs: [
                        { outputKey: 'out0', pixelStart: 0, pixelLength: 12 },
                        { outputKey: 'out0', pixelStart: 8, pixelLength: 12 },
                    ],
                },
                mode: 'edit',
                outputs: segmentsStateMock.outputs.value,
                active: false,
            },
        });

        expect(wrapper.text()).toContain('Runs on out0 cannot overlap within the same segment.');
        expect(wrapper.get('.editor-action-primary').attributes('disabled')).toBeDefined();
    });
});

describe('SegmentsPage', () => {
    it('loads on mount and wires list/editor events to the segments composable', async () => {
        const wrapper = mount(SegmentsPage);

        expect(segmentsStateMock.load).toHaveBeenCalledTimes(1);
        expect(wrapper.text()).toContain('Segments');

        await wrapper.get('.segment-card').trigger('click');
        await wrapper.get('.editor-action-primary').trigger('click');
        await wrapper.findAll('input[type="checkbox"]')[1]!.setValue(true);

        expect(segmentsStateMock.select).toHaveBeenCalledWith('seg0');
        expect(segmentsStateMock.save).toHaveBeenCalledTimes(1);
        expect(segmentsStateMock.setActive).toHaveBeenCalledWith('seg0', true);
    });
});