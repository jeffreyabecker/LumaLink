import { afterEach, describe, expect, it, vi } from 'vitest';

import type {
    HomepagePaletteCurationResponse,
    PaletteCatalogResponse,
    StoppedPaletteListResponse,
} from '@src/api/generated-client';

import { parsePaletteStops, serializePaletteStops, usePalettes } from './usePalettes';

const apiMock = {
    getPaletteCatalog: vi.fn<() => Promise<PaletteCatalogResponse>>(),
    listStoppedPalettes: vi.fn<() => Promise<StoppedPaletteListResponse>>(),
    getHomepagePaletteCuration: vi.fn<() => Promise<HomepagePaletteCurationResponse>>(),
    upsertStoppedPalette: vi.fn(),
    removeStoppedPalette: vi.fn(),
    setHomepagePaletteCuration: vi.fn(),
};

vi.mock('@src/composables/useApiClient', () => ({
    useApiClient: vi.fn(async () => apiMock),
}));

function createPaletteCatalogResponse(): PaletteCatalogResponse
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        palettes: [
            {
                kind: 'generator',
                id: 'lw.rainbow',
                displayName: 'Rainbow',
                stops: null,
                parameters: [],
            },
        ],
    };
}

function createStoppedPaletteResponse(): StoppedPaletteListResponse
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        palettes: [
            {
                kind: 'stopped',
                id: 'custom-dawn',
                displayName: 'Custom Dawn',
                stops: '0,010203|255,FDFCFB',
                parameters: [],
            },
        ],
    };
}

function createHomepageResponse(ids: Array<string> = ['custom-dawn']): HomepagePaletteCurationResponse
{
    return {
        schemaVersion: 1,
        stateVersion: 1,
        paletteIds: ids,
    };
}

afterEach(() => {
    vi.clearAllMocks();
});

describe('palette stop codecs', () => {
    it('round-trips stops through parse and serialize', () => {
        expect(serializePaletteStops(parsePaletteStops('255,FDFCFB|0,010203'))).toBe('0,010203|255,FDFCFB');
    });
});

describe('usePalettes', () => {
    it('loads built-in palettes, saved palettes, and homepage curation', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue({
            schemaVersion: 1,
            stateVersion: 1,
            palettes: [
                ...createPaletteCatalogResponse().palettes,
                {
                    kind: 'stopped',
                    id: 'custom-dawn',
                    displayName: 'Custom Dawn',
                    stops: '0,010203|255,FDFCFB',
                    parameters: [],
                },
            ],
        });
        apiMock.listStoppedPalettes.mockResolvedValue(createStoppedPaletteResponse());
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse());

        const store = usePalettes();
        await store.load();

        expect(store.status.value).toBe('ready');
        expect(store.savedPalettes.value).toHaveLength(1);
        expect(store.builtinPalettes.value).toHaveLength(1);
        expect(store.builtinPalettes.value[0]?.id).toBe('lw.rainbow');
        expect(store.homepagePaletteIds.value).toEqual(['custom-dawn']);
    });

    it('starts a create draft and saves with a generated slug id', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listStoppedPalettes
            .mockResolvedValueOnce({ schemaVersion: 1, stateVersion: 1, palettes: [] })
            .mockResolvedValueOnce({
                schemaVersion: 1,
                stateVersion: 2,
                palettes: [{ kind: 'stopped', id: 'aurora-dream', displayName: 'Aurora Dream', stops: '0,102030|255,F0E0D0', parameters: [] }],
            });
        apiMock.getHomepagePaletteCuration
            .mockResolvedValueOnce(createHomepageResponse([]))
            .mockResolvedValueOnce(createHomepageResponse(['aurora-dream']));
        apiMock.upsertStoppedPalette.mockResolvedValue({ schemaVersion: 1, stateVersion: 2, paletteId: 'aurora-dream' });
        apiMock.setHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['aurora-dream']));

        const store = usePalettes();
        await store.load();
        store.startCreate();
        store.patchDraft({
            displayName: 'Aurora Dream',
            stops: parsePaletteStops('0,102030|255,F0E0D0'),
            curated: true,
        });

        await store.save();

        expect(apiMock.upsertStoppedPalette).toHaveBeenCalledWith({
            kind: 'stopped',
            id: 'aurora-dream',
            displayName: 'Aurora Dream',
            parameters: [],
            stops: '0,102030|255,F0E0D0',
        });
        expect(apiMock.setHomepagePaletteCuration).toHaveBeenCalledWith({ paletteIds: ['aurora-dream'] });
        expect(store.selectedKey.value).toBe('aurora-dream');
        expect(store.draftMode.value).toBe('edit');
    });

    it('duplicates a built-in palette into a saved draft', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listStoppedPalettes.mockResolvedValue(createStoppedPaletteResponse());
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse());

        const store = usePalettes();
        await store.load();
        store.select('lw.rainbow');
        store.duplicate();

        expect(store.draftMode.value).toBe('create');
        expect(store.draft.value?.displayName).toBe('Rainbow Copy');
        expect(store.draft.value?.stops.length).toBeGreaterThan(0);
    });

    it('toggles homepage curation for a built-in palette', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listStoppedPalettes.mockResolvedValue(createStoppedPaletteResponse());
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['custom-dawn']));
        apiMock.setHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['custom-dawn', 'lw.rainbow']));

        const store = usePalettes();
        await store.load();
        await store.toggleCuration('lw.rainbow', true);

        expect(apiMock.setHomepagePaletteCuration).toHaveBeenCalledWith({ paletteIds: ['custom-dawn', 'lw.rainbow'] });
        expect(store.homepagePaletteIds.value).toEqual(['custom-dawn', 'lw.rainbow']);
    });

    it('reorders homepage palettes and preserves the requested order', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue({
            schemaVersion: 1,
            stateVersion: 1,
            palettes: [
                { kind: 'generator', id: 'lw.rainbow', displayName: 'Rainbow', stops: null, parameters: [] },
                { kind: 'generator', id: 'lw.random-cycle', displayName: 'Random Cycle', stops: null, parameters: [] },
            ],
        });
        apiMock.listStoppedPalettes.mockResolvedValue({
            schemaVersion: 1,
            stateVersion: 1,
            palettes: [{ kind: 'stopped', id: 'custom-dawn', displayName: 'Custom Dawn', stops: '0,010203|255,FDFCFB', parameters: [] }],
        });
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['custom-dawn', 'lw.rainbow', 'lw.random-cycle']));
        apiMock.setHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['lw.rainbow', 'custom-dawn', 'lw.random-cycle']));

        const store = usePalettes();
        await store.load();
        await store.moveHomepagePalette('lw.rainbow', -1);

        expect(apiMock.setHomepagePaletteCuration).toHaveBeenCalledWith({
            paletteIds: ['lw.rainbow', 'custom-dawn', 'lw.random-cycle'],
        });
        expect(store.homepagePaletteIds.value).toEqual(['lw.rainbow', 'custom-dawn', 'lw.random-cycle']);
        expect(store.homepagePosition('custom-dawn')).toBe(1);
    });

    it('reorders homepage palettes to an explicit target index', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue({
            schemaVersion: 1,
            stateVersion: 1,
            palettes: [
                { kind: 'generator', id: 'lw.rainbow', displayName: 'Rainbow', stops: null, parameters: [] },
                { kind: 'generator', id: 'lw.random-cycle', displayName: 'Random Cycle', stops: null, parameters: [] },
            ],
        });
        apiMock.listStoppedPalettes.mockResolvedValue({
            schemaVersion: 1,
            stateVersion: 1,
            palettes: [{ kind: 'stopped', id: 'custom-dawn', displayName: 'Custom Dawn', stops: '0,010203|255,FDFCFB', parameters: [] }],
        });
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['custom-dawn', 'lw.rainbow', 'lw.random-cycle']));
        apiMock.setHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['lw.rainbow', 'lw.random-cycle', 'custom-dawn']));

        const store = usePalettes();
        await store.load();
        await store.reorderHomepagePalette('custom-dawn', 2);

        expect(apiMock.setHomepagePaletteCuration).toHaveBeenCalledWith({
            paletteIds: ['lw.rainbow', 'lw.random-cycle', 'custom-dawn'],
        });
        expect(store.homepagePaletteIds.value).toEqual(['lw.rainbow', 'lw.random-cycle', 'custom-dawn']);
    });

    it('treats saved and animated as additive filters', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listStoppedPalettes.mockResolvedValue(createStoppedPaletteResponse());
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse());

        const store = usePalettes();
        await store.load();

        expect(store.selectedFilters.value).toEqual(['saved', 'animated']);

        store.toggleFilter('animated');
        expect(store.selectedFilters.value).toEqual(['saved']);

        store.toggleFilter('animated');
        expect(store.selectedFilters.value).toEqual(['saved', 'animated']);

        store.toggleFilter('saved');
        expect(store.selectedFilters.value).toEqual(['animated']);

        store.toggleFilter('animated');
        expect(store.selectedFilters.value).toEqual(['animated']);
    });

    it('applies curated hidden all visibility filtering to selection state', async () => {
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listStoppedPalettes.mockResolvedValue(createStoppedPaletteResponse());
        apiMock.getHomepagePaletteCuration.mockResolvedValue(createHomepageResponse(['custom-dawn']));

        const store = usePalettes();
        await store.load();

        store.select('custom-dawn');
        expect(store.selectedKey.value).toBe('custom-dawn');

        store.setVisibilityFilter('hidden');
        expect(store.selectedVisibilityFilter.value).toBe('hidden');
        expect(store.selectedKey.value).toBeNull();

        store.select('lw.rainbow');
        expect(store.selectedKey.value).toBe('lw.rainbow');

        store.setVisibilityFilter('curated');
        expect(store.selectedKey.value).toBeNull();

        store.setVisibilityFilter('all');
        expect(store.selectedVisibilityFilter.value).toBe('all');
        expect(store.matchesVisibilityFilter('custom-dawn')).toBe(true);
        expect(store.matchesVisibilityFilter('lw.rainbow')).toBe(true);
    });
});