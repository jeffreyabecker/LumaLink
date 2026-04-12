import { afterEach, describe, expect, it, vi } from 'vitest';

import { useScenes, type EffectCatalogEntry, type PaletteCatalogEntry } from './useScenes';

const apiMock = {
    getEffectCatalog: vi.fn<() => Promise<Array<EffectCatalogEntry>>>(),
    getPaletteCatalog: vi.fn<() => Promise<Array<PaletteCatalogEntry>>>(),
    listScenes: vi.fn<() => Promise<Array<Record<string, unknown>>>>(),
    getHomepageSceneIds: vi.fn<() => Promise<Array<string>>>(),
    upsertSceneDefinition: vi.fn(),
    removeSceneDefinition: vi.fn(),
    setHomepageSceneIds: vi.fn(),
};

vi.mock('@src/composables/useApiClient', () => ({
    useApiClient: vi.fn(async () => apiMock),
}));

function createEffectCatalogResponse(): Array<EffectCatalogEntry>
{
    return [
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
    ];
}

function createPaletteCatalogResponse(): Array<PaletteCatalogEntry>
{
    return [
        {
            kind: 'generator',
            id: 'lw.rainbow',
            displayName: 'Rainbow',
            stops: null,
            parameters: [],
        },
    ];
}

function createSceneLibraryResponse()
{
    return [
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
                    parameters: [
                        {
                            parameterId: 'speed',
                            value: 128,
                        },
                    ],
                },
            ],
        },
    ];
}

function createHomepageResponse(ids: Array<string> = ['ember-bloom'])
{
    return ids;
}

afterEach(() => {
    vi.clearAllMocks();
});

describe('useScenes', () => {
    it('loads scenes, catalogs, and homepage curation', async () => {
        apiMock.getEffectCatalog.mockResolvedValue(createEffectCatalogResponse());
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listScenes.mockResolvedValue(createSceneLibraryResponse());
        apiMock.getHomepageSceneIds.mockResolvedValue(createHomepageResponse());

        const store = useScenes();
        await store.load();

        expect(store.status.value).toBe('ready');
        expect(store.scenes.value).toHaveLength(1);
        expect(store.effectCatalog.value).toHaveLength(1);
        expect(store.builtInLookups.value).toHaveLength(0);
        expect(store.homepageSceneIds.value).toEqual(['ember-bloom']);
    });

    it('starts a create draft and saves with a generated slug id', async () => {
        apiMock.getEffectCatalog.mockResolvedValue(createEffectCatalogResponse());
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listScenes
            .mockResolvedValueOnce([])
            .mockResolvedValueOnce([
                {
                    schemaVersion: 1,
                    kind: 'scene-definition',
                    id: 'northern-glow',
                    displayName: 'Northern Glow',
                    description: 'Aurora style source.',
                    tags: ['cool'],
                    version: 1,
                    abstractParameters: [],
                    stages: [
                        {
                            stageIndex: 0,
                            effectId: 'fire.core',
                            parameters: [{ parameterId: 'speed', value: 192 }],
                        },
                    ],
                },
            ]);
        apiMock.getHomepageSceneIds
            .mockResolvedValueOnce(createHomepageResponse([]))
            .mockResolvedValueOnce(createHomepageResponse(['northern-glow']));
        apiMock.upsertSceneDefinition.mockResolvedValue('northern-glow');
        apiMock.setHomepageSceneIds.mockResolvedValue(createHomepageResponse(['northern-glow']));

        const store = useScenes();
        await store.load();
        store.startCreate();
        store.patchDraft({
            displayName: 'Northern Glow',
            description: 'Aurora style source.',
            tags: ['cool'],
            curated: true,
            stages: [
                {
                    stageIndex: 0,
                    effectId: 'fire.core',
                    parameters: { speed: 192 },
                },
            ],
        });

        await store.save();

        expect(apiMock.upsertSceneDefinition).toHaveBeenCalledWith(expect.objectContaining({
            sceneId: 'northern-glow',
            body: expect.objectContaining({
                id: 'northern-glow',
                displayName: 'Northern Glow',
            }),
        }));
        expect(apiMock.setHomepageSceneIds).toHaveBeenCalledWith({ sceneIds: ['northern-glow'] });
        expect(store.selectedKey.value).toBe('northern-glow');
        expect(store.draftMode.value).toBe('edit');
    });

    it('duplicates the current scene into a new draft', async () => {
        apiMock.getEffectCatalog.mockResolvedValue(createEffectCatalogResponse());
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listScenes.mockResolvedValue(createSceneLibraryResponse());
        apiMock.getHomepageSceneIds.mockResolvedValue(createHomepageResponse());

        const store = useScenes();
        await store.load();
        store.select('ember-bloom');
        store.duplicate();

        expect(store.draftMode.value).toBe('create');
        expect(store.draft.value?.displayName).toBe('Ember Bloom Copy');
        expect(store.draft.value?.curated).toBe(false);
    });

    it('toggles curation and reorders homepage scenes', async () => {
        apiMock.getEffectCatalog.mockResolvedValue(createEffectCatalogResponse());
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listScenes.mockResolvedValue([
            ...createSceneLibraryResponse(),
            {
                schemaVersion: 1,
                kind: 'scene-definition',
                id: 'polar-rush',
                displayName: 'Polar Rush',
                description: 'Second scene.',
                tags: [],
                version: 1,
                abstractParameters: [],
                stages: [
                    {
                        stageIndex: 0,
                        effectId: 'fire.core',
                        parameters: [{ parameterId: 'speed', value: 160 }],
                    },
                ],
            },
        ]);
        apiMock.getHomepageSceneIds.mockResolvedValue(createHomepageResponse(['ember-bloom']));
        apiMock.setHomepageSceneIds
            .mockResolvedValueOnce(createHomepageResponse(['ember-bloom', 'polar-rush']))
            .mockResolvedValueOnce(createHomepageResponse(['polar-rush', 'ember-bloom']));

        const store = useScenes();
        await store.load();

        await store.toggleCuration('polar-rush', true);
        await store.moveHomepageScene('polar-rush', -1);

        expect(apiMock.setHomepageSceneIds).toHaveBeenNthCalledWith(1, { sceneIds: ['ember-bloom', 'polar-rush'] });
        expect(apiMock.setHomepageSceneIds).toHaveBeenNthCalledWith(2, { sceneIds: ['polar-rush', 'ember-bloom'] });
        expect(store.homepageSceneIds.value).toEqual(['polar-rush', 'ember-bloom']);
    });

    it('clears selection when the visibility filter hides it', async () => {
        apiMock.getEffectCatalog.mockResolvedValue(createEffectCatalogResponse());
        apiMock.getPaletteCatalog.mockResolvedValue(createPaletteCatalogResponse());
        apiMock.listScenes.mockResolvedValue(createSceneLibraryResponse());
        apiMock.getHomepageSceneIds.mockResolvedValue(createHomepageResponse(['ember-bloom']));

        const store = useScenes();
        await store.load();
        store.select('ember-bloom');

        store.setVisibilityFilter('hidden');

        expect(store.selectedVisibilityFilter.value).toBe('hidden');
        expect(store.selectedKey.value).toBeNull();
    });
});