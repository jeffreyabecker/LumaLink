import { mount } from '@vue/test-utils';
import { ref } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';

import type { PaletteCatalogEntry, StoppedPaletteRecord } from '@src/api/generated-client';

const palettesStateMock = {
    savedPalettes: ref<Array<StoppedPaletteRecord>>([
        {
            id: 'custom-dawn',
            displayName: 'Custom Dawn',
            stops: '0,010203|255,FDFCFB',
        },
    ]),
    builtinPalettes: ref<Array<PaletteCatalogEntry>>([
        {
            id: 'lw.rainbow',
            displayName: 'Rainbow',
            parameters: [],
        },
    ]),
    homepagePaletteIds: ref<Array<string>>(['custom-dawn']),
    status: ref<'loading' | 'ready' | 'error'>('ready'),
    error: ref<string | null>(null),
    selectedKey: ref<string | null>('custom-dawn'),
    selectedFilters: ref<Array<'saved' | 'animated'>>(['saved', 'animated']),
    selectedSavedPalette: ref<StoppedPaletteRecord | null>({
        id: 'custom-dawn',
        displayName: 'Custom Dawn',
        stops: '0,010203|255,FDFCFB',
    }),
    selectedBuiltinPalette: ref<PaletteCatalogEntry | null>(null),
    draft: ref({
        id: 'custom-dawn',
        displayName: 'Custom Dawn',
        stops: [
            { index: 0, color: '010203' },
            { index: 255, color: 'FDFCFB' },
        ],
        curated: true,
    }),
    draftMode: ref<'create' | 'edit' | null>('edit'),
    load: vi.fn(async () => undefined),
    save: vi.fn(async () => undefined),
    remove: vi.fn(async () => undefined),
    select: vi.fn(),
    toggleFilter: vi.fn(),
    startCreate: vi.fn(),
    discard: vi.fn(),
    patchDraft: vi.fn(),
    duplicate: vi.fn(),
    toggleCuration: vi.fn(async () => undefined),
    moveHomepagePalette: vi.fn(async () => undefined),
    homepagePosition: vi.fn((id: string) => ['custom-dawn'].indexOf(id)),
    isCurated: vi.fn((id: string) => ['custom-dawn'].includes(id)),
};

vi.mock('../../../modules/palette_management/web/composables/usePalettes', async (importOriginal) => {
    const actual = await importOriginal<typeof import('../../../modules/palette_management/web/composables/usePalettes')>();
    return {
        ...actual,
        usePalettes: () => palettesStateMock,
    };
});

import PaletteEditor from '../../../modules/palette_management/web/pages/PalettesPage/PaletteEditor.vue';
import PaletteList from '../../../modules/palette_management/web/pages/PalettesPage/PaletteList.vue';
import PaletteViewer from '../../../modules/palette_management/web/pages/PalettesPage/PaletteViewer.vue';
import PalettesPage from '../../../modules/palette_management/web/pages/PalettesPage.vue';

afterEach(() => {
    vi.clearAllMocks();
});

describe('PaletteList', () => {
    it('renders saved palettes and emits select/create/tab changes', async () => {
        const wrapper = mount(PaletteList, {
            props: {
                savedPalettes: palettesStateMock.savedPalettes.value,
                builtinPalettes: palettesStateMock.builtinPalettes.value,
                homepagePaletteIds: palettesStateMock.homepagePaletteIds.value,
                selectedKey: 'custom-dawn',
                selectedFilters: ['saved', 'animated'],
            },
        });

        expect(wrapper.text()).toContain('Custom Dawn');
        expect(wrapper.text()).toContain('Saved');
        expect(wrapper.text()).toContain('Animated');
        expect(wrapper.text()).toContain('Featured');
        expect(wrapper.find('.button-icon').exists()).toBe(true);

        await wrapper.get('.palette-card').trigger('click');
        await wrapper.get('.palette-list-create').trigger('click');
        await wrapper.findAll('.palette-tab')[1]!.trigger('click');

        expect(wrapper.emitted('select')).toEqual([['custom-dawn']]);
        expect(wrapper.emitted('create')).toHaveLength(1);
        expect(wrapper.emitted('toggleFilter')).toEqual([['animated']]);
    });
});

describe('PaletteEditor', () => {
    it('renders, reorders stops, and emits draft mutations and actions', async () => {
        const wrapper = mount(PaletteEditor, {
            props: {
                draft: palettesStateMock.draft.value!,
                mode: 'edit',
                homepagePosition: 0,
                homepageCount: 1,
            },
        });

        expect(wrapper.text()).toContain('Custom Dawn');
        expect(wrapper.text()).toContain('Stops');
        expect(wrapper.findAll('.button-icon').length).toBeGreaterThan(0);

        await wrapper.findAll('.palette-stop-row')[0]!.trigger('dragstart');
        await wrapper.findAll('.palette-stop-row')[1]!.trigger('drop');

        await wrapper.find('input[type="text"]')!.setValue('Desk Glow');
        await wrapper.find('input[type="checkbox"]')!.setValue(false);
        await wrapper.get('.editor-action-primary').trigger('click');
        await wrapper.get('.editor-action-danger').trigger('click');

        expect(wrapper.emitted('patch')?.[0]).toEqual([{
            stops: [
                { index: 255, color: 'FDFCFB' },
                { index: 0, color: '010203' },
            ],
        }]);
        expect(wrapper.emitted('patch')?.[1]).toEqual([{ displayName: 'Desk Glow' }]);
        expect(wrapper.emitted('patch')?.[2]).toEqual([{ curated: false }]);
        expect(wrapper.emitted('save')).toHaveLength(1);
        expect(wrapper.emitted('delete')).toHaveLength(1);
    });
});

describe('PaletteViewer', () => {
    it('renders built-in palette details and emits actions', async () => {
        const wrapper = mount(PaletteViewer, {
            props: {
                palette: palettesStateMock.builtinPalettes.value[0]!,
                curated: false,
                homepagePosition: -1,
                homepageCount: 1,
            },
        });

        expect(wrapper.text()).toContain('Rainbow');
        expect(wrapper.find('.button-icon').exists()).toBe(true);

        await wrapper.find('input[type="checkbox"]')!.setValue(true);
        await wrapper.get('.viewer-action').trigger('click');

        expect(wrapper.emitted('toggleCuration')).toEqual([[true]]);
        expect(wrapper.emitted('duplicate')).toHaveLength(1);
    });
});

describe('PalettesPage', () => {
    it('loads on mount and wires editor actions to the palettes store', async () => {
        const wrapper = mount(PalettesPage);

        expect(palettesStateMock.load).toHaveBeenCalledTimes(1);
        expect(wrapper.text()).toContain('Palettes');

        await wrapper.get('.editor-action-primary').trigger('click');
        expect(palettesStateMock.save).toHaveBeenCalledTimes(1);
    });

    it('wires homepage ordering controls to the palettes store', async () => {
        palettesStateMock.homepagePaletteIds.value = ['custom-dawn', 'lw.rainbow'];
        palettesStateMock.selectedKey.value = 'custom-dawn';
        palettesStateMock.draft.value = {
            id: 'custom-dawn',
            displayName: 'Custom Dawn',
            stops: [
                { index: 0, color: '010203' },
                { index: 255, color: 'FDFCFB' },
            ],
            curated: true,
        };
        palettesStateMock.homepagePosition.mockImplementation((id: string) => ['custom-dawn', 'lw.rainbow'].indexOf(id));

        const wrapper = mount(PalettesPage);
        const moveButtons = wrapper.findAll('button').filter((candidate) => candidate.text().includes('Move'));
        await moveButtons[1]!.trigger('click');

        expect(palettesStateMock.moveHomepagePalette).toHaveBeenCalledWith('custom-dawn', 1);
    });
});