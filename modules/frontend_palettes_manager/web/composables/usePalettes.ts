import { computed, ref } from 'vue';

import { useApiClient } from '@src/composables/useApiClient';
import { usePageData } from '@src/composables/usePageData';
import { isJsonSchema, type JsonSchema } from '@src/types/jsonSchema';

export type PaletteFilter = 'saved' | 'animated';
export type PaletteVisibilityFilter = 'all' | 'curated' | 'hidden';
export type PaletteDraftMode = 'create' | 'edit' | null;

export interface PaletteCatalogEntry
{
    kind: 'generator' | 'stopped';
    id: string;
    displayName: string;
    stops?: string | null;
    parameters: JsonSchema;
}

export interface HomepagePaletteListItem
{
    id: string;
    displayName: string;
    kind: 'saved' | 'animated';
    previewStops: Array<PaletteStop>;
    parameterCount: number;
}

export interface PaletteStop
{
    index: number;
    color: string;
}

export interface PaletteDraft
{
    id: string;
    displayName: string;
    stops: Array<PaletteStop>;
    curated: boolean;
}

function isHexColor(value: string)
{
    return /^[0-9A-F]{6}$/i.test(value);
}

function normalizeHexColor(value: string)
{
    const candidate = value.trim().replace(/^#/, '').toUpperCase();
    return isHexColor(candidate) ? candidate : '000000';
}

export function parsePaletteStops(stops: string): Array<PaletteStop>
{
    if (!stops.trim())
    {
        return [];
    }

    return stops
        .split('|')
        .map((entry) => entry.trim())
        .filter(Boolean)
        .map((entry) => {
            const [indexPart = '', colorPart = ''] = entry.split(',', 2);
            const nextIndex = Math.min(255, Math.max(0, Number(indexPart.trim() || 0)));
            return {
                index: Number.isFinite(nextIndex) ? nextIndex : 0,
                color: normalizeHexColor(colorPart),
            } satisfies PaletteStop;
        })
        .sort((left, right) => left.index - right.index);
}

export function serializePaletteStops(stops: ReadonlyArray<PaletteStop>)
{
    return [...stops]
        .map((stop) => ({
            index: Math.min(255, Math.max(0, Math.round(Number(stop.index) || 0))),
            color: normalizeHexColor(stop.color),
        }))
        .sort((left, right) => left.index - right.index)
        .map((stop) => `${stop.index},${stop.color}`)
        .join('|');
}

function clonePaletteStops(stops: ReadonlyArray<PaletteStop>)
{
    return stops.map((stop) => ({ ...stop }));
}

function cloneDraft(draft: PaletteDraft): PaletteDraft
{
    return {
        ...draft,
        stops: clonePaletteStops(draft.stops),
    };
}

function createHash(value: string)
{
    let hash = 0;
    for (let index = 0; index < value.length; index += 1)
    {
        hash = ((hash << 5) - hash) + value.charCodeAt(index);
        hash |= 0;
    }
    return hash >>> 0;
}

function hashToColor(hash: number)
{
    const red = (hash & 0xff).toString(16).padStart(2, '0');
    const green = ((hash >> 8) & 0xff).toString(16).padStart(2, '0');
    const blue = ((hash >> 16) & 0xff).toString(16).padStart(2, '0');
    return `${red}${green}${blue}`.toUpperCase();
}

function createBuiltinSeedStops(seed: string): Array<PaletteStop>
{
    const first = createHash(`${seed}:0`);
    const second = createHash(`${seed}:1`);
    const third = createHash(`${seed}:2`);
    return [
        { index: 0, color: hashToColor(first) },
        { index: 128, color: hashToColor(second) },
        { index: 255, color: hashToColor(third) },
    ];
}

export function createPaletteGradient(stops: ReadonlyArray<PaletteStop>)
{
    if (stops.length === 0)
    {
        return 'linear-gradient(90deg, #1b2230 0%, #4b5568 100%)';
    }

    const orderedStops = [...stops].sort((left, right) => left.index - right.index);
    const segments = orderedStops.map((stop) => `#${normalizeHexColor(stop.color)} ${Math.round((stop.index / 255) * 100)}%`);
    return `linear-gradient(90deg, ${segments.join(', ')})`;
}

export function createBuiltinPaletteGradient(id: string)
{
    return createPaletteGradient(createBuiltinSeedStops(id));
}

function slugifyDisplayName(value: string)
{
    const slug = value
        .trim()
        .toLowerCase()
        .replace(/[^a-z0-9]+/g, '-')
        .replace(/^-+|-+$/g, '');
    return slug || 'palette';
}

function createUniquePaletteId(displayName: string, usedIds: ReadonlySet<string>)
{
    const base = slugifyDisplayName(displayName);
    if (!usedIds.has(base))
    {
        return base;
    }

    let suffix = 2;
    while (usedIds.has(`${base}-${suffix}`))
    {
        suffix += 1;
    }

    return `${base}-${suffix}`;
}

function createDraftFromSavedPalette(record: PaletteCatalogEntry, curated: boolean): PaletteDraft
{
    return {
        id: record.id,
        displayName: record.displayName,
        stops: parsePaletteStops(record.stops ?? ''),
        curated,
    };
}

function createDefaultDraft(): PaletteDraft
{
    return {
        id: '',
        displayName: '',
        stops: [
            { index: 0, color: '000000' },
            { index: 255, color: 'FFFFFF' },
        ],
        curated: false,
    };
}

function ensurePaletteIds(ids: ReadonlyArray<string>)
{
    const orderedIds: Array<string> = [];
    const seen = new Set<string>();
    for (const id of ids)
    {
        if (!id || seen.has(id))
        {
            continue;
        }

        seen.add(id);
        orderedIds.push(id);
    }
    return orderedIds;
}

function moveArrayItem<TValue>(values: ReadonlyArray<TValue>, fromIndex: number, toIndex: number)
{
    if (fromIndex === toIndex || fromIndex < 0 || toIndex < 0 || fromIndex >= values.length || toIndex >= values.length)
    {
        return [...values];
    }

    const nextValues = [...values];
    const [movedValue] = nextValues.splice(fromIndex, 1);
    if (movedValue === undefined)
    {
        return nextValues;
    }

    nextValues.splice(toIndex, 0, movedValue);
    return nextValues;
}

export function usePalettes()
{
    const savedPalettes = ref<Array<PaletteCatalogEntry>>([]);
    const builtinPalettes = ref<Array<PaletteCatalogEntry>>([]);
    const homepagePaletteIds = ref<Array<string>>([]);
    const selectedKey = ref<string | null>(null);
    const selectedFilters = ref<Array<PaletteFilter>>(['saved', 'animated']);
    const selectedVisibilityFilter = ref<PaletteVisibilityFilter>('all');
    const draft = ref<PaletteDraft | null>(null);
    const draftMode = ref<PaletteDraftMode>(null);
    const baselineDraft = ref<PaletteDraft | null>(null);

    const savedPaletteMap = computed(() => new Map(savedPalettes.value.map((palette) => [palette.id, palette])));
    const builtinPaletteMap = computed(() => new Map(builtinPalettes.value.map((palette) => [palette.id, palette])));
    const selectedSavedPalette = computed(() => selectedKey.value ? (savedPaletteMap.value.get(selectedKey.value) ?? null) : null);
    const selectedBuiltinPalette = computed(() => selectedKey.value ? (builtinPaletteMap.value.get(selectedKey.value) ?? null) : null);
    const savedFilterEnabled = computed(() => selectedFilters.value.includes('saved'));
    const animatedFilterEnabled = computed(() => selectedFilters.value.includes('animated'));

    function isCurated(id: string)
    {
        return homepagePaletteIds.value.includes(id);
    }

    function homepagePosition(id: string)
    {
        return homepagePaletteIds.value.indexOf(id);
    }

    function matchesVisibilityFilter(id: string)
    {
        if (selectedVisibilityFilter.value === 'all')
        {
            return true;
        }

        const curated = isCurated(id);
        return selectedVisibilityFilter.value === 'curated' ? curated : !curated;
    }

    function syncSelectionVisibility()
    {
        if (!selectedKey.value)
        {
            return;
        }

        if (selectedSavedPalette.value && !savedFilterEnabled.value)
        {
            selectedKey.value = null;
        }

        if (selectedBuiltinPalette.value && !animatedFilterEnabled.value)
        {
            selectedKey.value = null;
        }

        if (selectedKey.value && !matchesVisibilityFilter(selectedKey.value))
        {
            selectedKey.value = null;
        }
    }

    function syncDraftFromSelection()
    {
        if (draftMode.value === 'create')
        {
            return;
        }

        const selectedPalette = selectedSavedPalette.value;
        if (!selectedPalette)
        {
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
            return;
        }

        const nextDraft = createDraftFromSavedPalette(selectedPalette, isCurated(selectedPalette.id));
        draft.value = nextDraft;
        draftMode.value = 'edit';
        baselineDraft.value = cloneDraft(nextDraft);
    }

    const pageData = usePageData(async () => {
        const api = await useApiClient();
        return Promise.all([
            api.getPaletteCatalog(),
            api.getHomepagePaletteCuration(),
        ] as const);
    }, {
        onSuccess: ([paletteCatalogResponse, homepageResponse]: [unknown, unknown]) => {
            const allPalettes = Array.isArray(paletteCatalogResponse)
                ? paletteCatalogResponse
                    .map((entry) => normalizePaletteCatalogEntry(entry))
                    .filter((entry): entry is PaletteCatalogEntry => entry !== null && entry.id.length > 0)
                : [];
            savedPalettes.value = allPalettes.filter((palette) => palette.kind === 'stopped');
            builtinPalettes.value = allPalettes.filter((palette) => palette.kind !== 'stopped');
            homepagePaletteIds.value = ensurePaletteIds(
                Array.isArray(homepageResponse) ? homepageResponse.filter((entry): entry is string => typeof entry === 'string') : [],
            );

            if (selectedKey.value && !selectedSavedPalette.value && !selectedBuiltinPalette.value)
            {
                selectedKey.value = null;
            }

            syncSelectionVisibility();

            syncDraftFromSelection();
        },
    });

    function select(key: string)
    {
        selectedKey.value = key;
        syncDraftFromSelection();
    }

    function toggleFilter(filter: PaletteFilter)
    {
        if (selectedFilters.value.includes(filter))
        {
            if (selectedFilters.value.length === 1)
            {
                return;
            }

            selectedFilters.value = selectedFilters.value.filter((value) => value !== filter);
        }
        else
        {
            selectedFilters.value = [...selectedFilters.value, filter];
        }

        syncSelectionVisibility();
        syncDraftFromSelection();
    }

    function setVisibilityFilter(filter: PaletteVisibilityFilter)
    {
        selectedVisibilityFilter.value = filter;
        syncSelectionVisibility();
        syncDraftFromSelection();
    }

    function startCreate(seed?: Partial<PaletteDraft>)
    {
        if (!selectedFilters.value.includes('saved'))
        {
            selectedFilters.value = [...selectedFilters.value, 'saved'];
        }

        selectedKey.value = null;
        draftMode.value = 'create';
        draft.value = {
            ...createDefaultDraft(),
            ...seed,
            stops: clonePaletteStops(seed?.stops ?? createDefaultDraft().stops),
            curated: seed?.curated ?? false,
        };
        baselineDraft.value = draft.value ? cloneDraft(draft.value) : null;
    }

    function patchDraft(patch: Partial<PaletteDraft>)
    {
        if (!draft.value)
        {
            return;
        }

        draft.value = {
            id: patch.id ?? draft.value.id,
            displayName: patch.displayName ?? draft.value.displayName,
            stops: patch.stops ? clonePaletteStops(patch.stops) : clonePaletteStops(draft.value.stops),
            curated: patch.curated ?? draft.value.curated,
        };
    }

    function discard()
    {
        if (draftMode.value === 'edit' && baselineDraft.value)
        {
            draft.value = cloneDraft(baselineDraft.value);
            return;
        }

        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
    }

    function duplicate(source?: PaletteCatalogEntry)
    {
        const nextSource = source ?? selectedSavedPalette.value ?? selectedBuiltinPalette.value;
        if (!nextSource)
        {
            startCreate();
            return;
        }

        if (nextSource.kind === 'stopped' && nextSource.stops)
        {
            startCreate({
                displayName: `${nextSource.displayName} Copy`,
                stops: parsePaletteStops(nextSource.stops),
            });
            return;
        }

        startCreate({
            displayName: `${nextSource.displayName} Copy`,
            stops: createBuiltinSeedStops(nextSource.id),
        });
    }

    async function save()
    {
        if (!draft.value)
        {
            return;
        }

        if (!draft.value.displayName.trim())
        {
            throw new Error('Palette drafts require a display name.');
        }

        if (draft.value.stops.length === 0)
        {
            throw new Error('Palette drafts require at least one stop.');
        }

        const usedIds = new Set<string>([
            ...savedPalettes.value.map((palette) => palette.id),
            ...builtinPalettes.value.map((palette) => palette.id),
        ]);

        if (draftMode.value === 'edit' && draft.value.id)
        {
            usedIds.delete(draft.value.id);
        }

        const paletteId = draft.value.id || createUniquePaletteId(draft.value.displayName, usedIds);
        const api = await useApiClient();
        await api.upsertPalette({
            paletteId,
            body: {
                kind: 'stopped',
                id: paletteId,
                displayName: draft.value.displayName.trim(),
                parameters: {
                    type: 'object',
                    additionalProperties: false,
                    properties: {},
                },
                stops: serializePaletteStops(draft.value.stops),
            },
        });

        const nextHomepageIds = draft.value.curated
            ? ensurePaletteIds([...homepagePaletteIds.value, paletteId])
            : homepagePaletteIds.value.filter((id) => id !== paletteId);

        await api.setHomepagePaletteCuration({ paletteIds: nextHomepageIds });

        selectedKey.value = paletteId;
        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
        await pageData.load();
        syncDraftFromSelection();
    }

    async function remove(key: string)
    {
        const api = await useApiClient();
        await api.removePalette({ paletteId: key });

        if (selectedKey.value === key)
        {
            selectedKey.value = null;
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
        }

        await pageData.load();
    }

    async function toggleCuration(key: string, nextValue?: boolean)
    {
        const alreadyCurated = isCurated(key);
        const shouldCurate = nextValue ?? !alreadyCurated;
        const nextIds = shouldCurate
            ? ensurePaletteIds([...homepagePaletteIds.value, key])
            : homepagePaletteIds.value.filter((id) => id !== key);

        const api = await useApiClient();
        await api.setHomepagePaletteCuration({ paletteIds: nextIds });
        homepagePaletteIds.value = nextIds;

        if (draft.value && draft.value.id === key)
        {
            draft.value = {
                ...draft.value,
                curated: shouldCurate,
                stops: clonePaletteStops(draft.value.stops),
            };
            baselineDraft.value = baselineDraft.value ? {
                ...baselineDraft.value,
                curated: shouldCurate,
                stops: clonePaletteStops(baselineDraft.value.stops),
            } : null;
        }

        syncSelectionVisibility();
        syncDraftFromSelection();
    }

    async function moveHomepagePalette(key: string, direction: -1 | 1)
    {
        const fromIndex = homepagePosition(key);
        if (fromIndex < 0)
        {
            return;
        }

        const toIndex = fromIndex + direction;
        if (toIndex < 0 || toIndex >= homepagePaletteIds.value.length)
        {
            return;
        }

        const nextIds = moveArrayItem(homepagePaletteIds.value, fromIndex, toIndex);
        const api = await useApiClient();
        await api.setHomepagePaletteCuration({ paletteIds: nextIds });
        homepagePaletteIds.value = nextIds;

        if (draft.value && draft.value.id === key)
        {
            draft.value = {
                ...draft.value,
                stops: clonePaletteStops(draft.value.stops),
            };
        }
    }

    async function reorderHomepagePalette(key: string, toIndex: number)
    {
        const fromIndex = homepagePosition(key);
        if (fromIndex < 0 || toIndex < 0 || toIndex >= homepagePaletteIds.value.length || fromIndex === toIndex)
        {
            return;
        }

        const nextIds = moveArrayItem(homepagePaletteIds.value, fromIndex, toIndex);
        const api = await useApiClient();
        await api.setHomepagePaletteCuration({ paletteIds: nextIds });
        homepagePaletteIds.value = nextIds;

        if (draft.value && draft.value.id === key)
        {
            draft.value = {
                ...draft.value,
                stops: clonePaletteStops(draft.value.stops),
            };
        }
    }

    return {
        savedPalettes,
        builtinPalettes,
        homepagePaletteIds,
        status: pageData.status,
        error: pageData.error,
        selectedKey,
        selectedFilters,
        selectedVisibilityFilter,
        savedFilterEnabled,
        animatedFilterEnabled,
        selectedSavedPalette,
        selectedBuiltinPalette,
        draft,
        draftMode,
        load: pageData.load,
        save,
        remove,
        select,
        toggleFilter,
        setVisibilityFilter,
        startCreate,
        discard,
        patchDraft,
        duplicate,
        toggleCuration,
        moveHomepagePalette,
        reorderHomepagePalette,
        homepagePosition,
        isCurated,
        matchesVisibilityFilter,
    };
}

function normalizePaletteCatalogEntry(entry: unknown): PaletteCatalogEntry | null
{
    if (!entry || typeof entry !== 'object')
    {
        return null;
    }

    const candidate = entry as Record<string, unknown>;
    return {
        kind: candidate.kind === 'stopped' ? 'stopped' : 'generator',
        id: typeof candidate.id === 'string' ? candidate.id : '',
        displayName: typeof candidate.displayName === 'string' ? candidate.displayName : '',
        stops: typeof candidate.stops === 'string' || candidate.stops === null ? candidate.stops : null,
        parameters: isJsonSchema(candidate.parameters) ? candidate.parameters : {},
    };
}