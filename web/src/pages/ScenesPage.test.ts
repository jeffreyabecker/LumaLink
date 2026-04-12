import { mount } from '@vue/test-utils';
import { ref } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';

import type { EffectCatalogEntry, SceneBuiltInLookupDefinition, SceneDefinitionRecord } from '../../../modules/scene_management/web/composables/useScenes';

const scenesStateMock = {
    scenes: ref<Array<SceneDefinitionRecord>>([
        {
            schemaVersion: 1,
            kind: 'scene-definition',
            id: 'ember-bloom',
            displayName: 'Ember Bloom',
            description: 'Warm fire source.',
            tags: ['warm', 'ambient'],
            version: 1,
            abstractParameters: [],
            stages: [
                {
                    stageIndex: 0,
                    effectId: 'fire.core',
                    parameters: {
                        speed: 128,
                    },
                },
            ],
        },
    ]),
    effectCatalog: ref<Array<EffectCatalogEntry>>([
        {
            id: 'fire.core',
            displayName: 'Fire',
            sourceModule: 'fire',
            description: 'Animated fire source.',
            tags: 'source',
            parameters: [
                {
                    id: 'speed',
                    displayName: 'Speed',
                    icon: 'speed',
                    valueType: 'integer',
                    controlType: 'slider',
                    initialValue: 128,
                    minValue: 0,
                    maxValue: 255,
                    options: [],
                },
            ],
        },
    ]),
    builtInLookups: ref<Array<SceneBuiltInLookupDefinition>>([
        {
            builtInType: 'waveform',
            choices: [
                { displayName: 'Sine', value: 'sine' },
                { displayName: 'Triangle', value: 'triangle' },
            ],
        },
    ]),
    homepageSceneIds: ref<Array<string>>(['ember-bloom']),
    status: ref<'loading' | 'ready' | 'error'>('ready'),
    error: ref<string | null>(null),
    selectedKey: ref<string | null>('ember-bloom'),
    selectedVisibilityFilter: ref<'all' | 'curated' | 'hidden'>('all'),
    draft: ref({
        schemaVersion: 1,
        kind: 'scene-definition' as const,
        id: 'ember-bloom',
        displayName: 'Ember Bloom',
        description: 'Warm fire source.',
        tags: ['warm', 'ambient'],
        version: 1,
        abstractParameters: [
            {
                id: 'speed',
                displayName: 'Speed',
                type: 'Slider' as const,
                minValue: 0,
                maxValue: 255,
                defaultValue: 128,
                choices: [],
                unit: '%',
            },
        ],
        stages: [
            {
                stageIndex: 0,
                effectId: 'fire.core',
                parameters: {
                    speed: { expr: 'speed' },
                },
            },
        ],
        curated: true,
    }),
    draftMode: ref<'create' | 'edit' | null>('edit'),
    selectedScene: ref<SceneDefinitionRecord | null>(null),
    load: vi.fn(async () => undefined),
    save: vi.fn(async () => undefined),
    remove: vi.fn(async () => undefined),
    select: vi.fn(),
    startCreate: vi.fn(),
    discard: vi.fn(),
    patchDraft: vi.fn(),
    duplicate: vi.fn(),
    setVisibilityFilter: vi.fn(),
    reorderHomepageScene: vi.fn(async () => undefined),
    moveHomepageScene: vi.fn(async () => undefined),
    homepagePosition: vi.fn((id: string) => ['ember-bloom'].indexOf(id)),
};

scenesStateMock.selectedScene.value = scenesStateMock.scenes.value[0] ?? null;

vi.mock('../../../modules/scene_management/web/composables/useScenes', async (importOriginal) => {
    const actual = await importOriginal<typeof import('../../../modules/scene_management/web/composables/useScenes')>();
    return {
        ...actual,
        useScenes: () => scenesStateMock,
    };
});

import AbstractParameterEditor from '../../../modules/scene_management/web/pages/ScenesPage/AbstractParameterEditor.vue';
import SceneEditor from '../../../modules/scene_management/web/pages/ScenesPage/SceneEditor.vue';
import SceneList from '../../../modules/scene_management/web/pages/ScenesPage/SceneList.vue';
import SceneStageEditor from '../../../modules/scene_management/web/pages/ScenesPage/SceneStageEditor.vue';
import ScenesPage from '../../../modules/scene_management/web/pages/ScenesPage.vue';

afterEach(() => {
    vi.clearAllMocks();
});

describe('SceneList', () => {
    it('renders scenes and emits select/create/filter events', async () => {
        const wrapper = mount(SceneList, {
            props: {
                scenes: scenesStateMock.scenes.value,
                homepageSceneIds: scenesStateMock.homepageSceneIds.value,
                selectedKey: 'ember-bloom',
                selectedVisibilityFilter: 'all',
            },
        });

        expect(wrapper.text()).toContain('Ember Bloom');
        expect(wrapper.text()).toContain('Warm fire source.');
        expect(wrapper.text()).toContain('Featured');

        await wrapper.get('.scene-card').trigger('click');
        await wrapper.get('.scene-list-create').trigger('click');
        await wrapper.findAll('.scene-tab')[0]!.trigger('click');

        expect(wrapper.emitted('select')).toEqual([['ember-bloom']]);
        expect(wrapper.emitted('create')).toHaveLength(1);
        expect(wrapper.emitted('setVisibilityFilter')).toEqual([['curated']]);
    });

    it('emits homepage reorder events from drag and drop', async () => {
        const wrapper = mount(SceneList, {
            props: {
                scenes: [
                    ...scenesStateMock.scenes.value,
                    {
                        ...scenesStateMock.scenes.value[0]!,
                        id: 'polar-rush',
                        displayName: 'Polar Rush',
                    },
                ],
                homepageSceneIds: ['ember-bloom', 'polar-rush'],
                selectedKey: null,
                selectedVisibilityFilter: 'all',
            },
        });

        await wrapper.get('.scene-drag-handle').trigger('dragstart');
        await wrapper.findAll('.scene-card')[1]!.trigger('drop');

        expect(wrapper.emitted('reorderHome')).toEqual([['ember-bloom', 1]]);
    });
});

describe('AbstractParameterEditor', () => {
    it('renders parameters and emits updates', async () => {
        const wrapper = mount(AbstractParameterEditor, {
            props: {
                parameters: scenesStateMock.draft.value!.abstractParameters,
                builtInLookups: scenesStateMock.builtInLookups.value,
            },
        });

        expect(wrapper.text()).toContain('Abstract parameters');
        await wrapper.findAll('input[type="text"]')[0]!.setValue('tempo');

        expect(wrapper.emitted('update')?.[0]?.[0]?.[0]?.id).toBe('tempo');
    });
});

describe('SceneStageEditor', () => {
    it('renders stages and emits updates for binding changes', async () => {
        const wrapper = mount(SceneStageEditor, {
            props: {
                stages: scenesStateMock.draft.value!.stages,
                effectCatalog: scenesStateMock.effectCatalog.value,
                abstractParameters: scenesStateMock.draft.value!.abstractParameters,
            },
        });

        expect(wrapper.text()).toContain('Stages');
        await wrapper.findAll('select')[1]!.setValue('literal');

        const firstUpdate = wrapper.emitted('update')?.[0]?.[0] as Array<{ parameters: Record<string, unknown> }>;
        await wrapper.setProps({ stages: firstUpdate as never });
        await wrapper.find('input[type="number"]')!.setValue('200');

        const secondUpdate = wrapper.emitted('update')?.[1]?.[0] as Array<{ parameters: Record<string, unknown> }>;
        expect(firstUpdate[0]!.parameters.speed).toBe(128);
        expect(secondUpdate[0]!.parameters.speed).toBe(200);
    });
});

describe('SceneEditor', () => {
    it('renders diagnostics and emits patch/save/delete actions', async () => {
        const wrapper = mount(SceneEditor, {
            props: {
                draft: scenesStateMock.draft.value!,
                mode: 'edit',
                effectCatalog: scenesStateMock.effectCatalog.value,
                builtInLookups: scenesStateMock.builtInLookups.value,
                homepagePosition: 0,
                homepageCount: 1,
            },
        });

        expect(wrapper.text()).toContain('Scene editor');
        expect(wrapper.text()).toContain('Diagnostics');

        await wrapper.findAll('input[type="text"]')[0]!.setValue('Desk Ember');
        await wrapper.get('.editor-action-primary').trigger('click');
        await wrapper.get('.editor-action-danger').trigger('click');

        expect(wrapper.emitted('patch')?.[0]).toEqual([{ displayName: 'Desk Ember' }]);
        expect(wrapper.emitted('save')).toHaveLength(1);
        expect(wrapper.emitted('delete')).toHaveLength(1);
    });
});

describe('ScenesPage', () => {
    it('loads on mount and wires page actions to the scenes composable', async () => {
        const wrapper = mount(ScenesPage);

        expect(scenesStateMock.load).toHaveBeenCalledTimes(1);
        expect(wrapper.text()).toContain('Scenes');

        await wrapper.get('.scene-card').trigger('click');
        await wrapper.get('.editor-action-primary').trigger('click');

        expect(scenesStateMock.select).toHaveBeenCalledWith('ember-bloom');
        expect(scenesStateMock.save).toHaveBeenCalledTimes(1);
    });
});