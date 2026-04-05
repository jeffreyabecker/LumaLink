import { createApi } from '@shell/api';
import type { EffectParameterDescriptor, PaletteCatalogEntry } from '@shell/api/generated-client';
import { createStore } from '@shell/store';

import './components';

import {
  type PaletteCardView,
  type PaletteEditorState,
  type PaletteReadonlyState,
  type PaletteStopDraft,
  type SavedPaletteDraft,
} from './components';

const SavedPalettePrefix = 'palettes/stops/';
const PaletteCurationKey = 'palettes/curation';

interface StoppedPaletteRecord
{
  schemaVersion: number;
  kind: 'stopped-palette';
  id: string;
  displayName: string;
  stops: string;
}

interface PaletteCurationRecord
{
  schemaVersion: number;
  curatedSavedPaletteIds: string[];
  curatedBuiltInPaletteIds: string[];
}

interface SavedPaletteEntry
{
  id: string;
  displayName: string;
  stops: string;
}

interface PageState
{
  savedPalettes: SavedPaletteEntry[];
  builtInPalettes: PaletteCatalogEntry[];
  curation: PaletteCurationRecord;
  status: 'loading' | 'ready' | 'error';
  selectedKey: string | null;
  draft: SavedPaletteDraft | null;
  baseline: SavedPaletteDraft | null;
  draftMode: 'create' | 'edit' | null;
  activeTab: 'saved' | 'builtin';
  error: string | null;
  notice: string | null;
}

export function parsePaletteStops(stops: string)
{
  const entries = stops
    .split('|')
    .map((entry) => entry.trim())
    .filter(Boolean);

  const stopDrafts: PaletteStopDraft[] = [];
  for (const entry of entries)
  {
    const [rawIndex, rawColor] = entry.split(',');
    const index = Number.parseInt((rawIndex ?? '').trim(), 10);
    const color = normalizeColor(rawColor ?? '000000');
    if (!Number.isInteger(index) || index < 0 || index > 255)
    {
      throw new Error(`Stop '${entry}' has an invalid index.`);
    }
    if (!/^[0-9A-F]{6}$/.test(color))
    {
      throw new Error(`Stop '${entry}' has an invalid color. Use 6-digit hex without #.`);
    }
    stopDrafts.push({ index, color });
  }

  return stopDrafts.sort((left, right) => left.index - right.index);
}

export function serializePaletteStops(stops: PaletteStopDraft[])
{
  return [...stops]
    .sort((left, right) => left.index - right.index)
    .map((stop) => `${Math.max(0, Math.min(255, stop.index))},${normalizeColor(stop.color)}`)
    .join('|');
}

export function buildPaletteRecord(draft: SavedPaletteDraft)
{
  return {
    schemaVersion: 1,
    kind: 'stopped-palette',
    id: draft.id.trim(),
    displayName: draft.displayName.trim(),
    stops: serializePaletteStops(draft.stopDrafts),
  } satisfies StoppedPaletteRecord;
}

function createDefaultCuration(): PaletteCurationRecord
{
  return {
    schemaVersion: 1,
    curatedSavedPaletteIds: [],
    curatedBuiltInPaletteIds: [],
  };
}

function normalizeColor(value: string)
{
  return value.trim().replace(/^#/, '').toUpperCase();
}

function buildGradient(stops: string)
{
  let parsedStops: PaletteStopDraft[] = [];
  try
  {
    parsedStops = parsePaletteStops(stops);
  }
  catch
  {
    return 'linear-gradient(90deg, #0f172a, #1e293b)';
  }

  if (parsedStops.length === 0)
  {
    return 'linear-gradient(90deg, #0f172a, #1e293b)';
  }

  const parts = parsedStops.map((stop) => `#${stop.color} ${Math.round((stop.index / 255) * 100)}%`);
  return `linear-gradient(90deg, ${parts.join(', ')})`;
}

function getSavedEntryId(id: string)
{
  return `saved:${id}`;
}

function getBuiltInEntryId(id: string)
{
  return `builtin:${id}`;
}

function getErrorMessage(error: unknown)
{
  return error instanceof Error ? error.message : String(error);
}

function cloneDraft(draft: SavedPaletteDraft): SavedPaletteDraft
{
  return {
    id: draft.id,
    displayName: draft.displayName,
    stops: draft.stops,
    stopDrafts: draft.stopDrafts.map((stop) => ({ ...stop })),
    available: draft.available,
  };
}

function slugify(value: string)
{
  return value
    .trim()
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '');
}

export function suggestPaletteId(displayName: string, savedPalettes: SavedPaletteEntry[], currentId = '')
{
  const base = slugify(displayName) || 'palette';
  const usedIds = new Set(savedPalettes.map((entry) => entry.id).filter((id) => id !== currentId));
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

function buildDraftFromSaved(entry: SavedPaletteEntry, curation: PaletteCurationRecord): SavedPaletteDraft
{
  return {
    id: entry.id,
    displayName: entry.displayName,
    stops: entry.stops,
    stopDrafts: parsePaletteStops(entry.stops),
    available: curation.curatedSavedPaletteIds.includes(entry.id),
  };
}

function createDraft(savedPalettes: SavedPaletteEntry[]): SavedPaletteDraft
{
  return {
    id: '',
    displayName: '',
    stops: '0,000000|255,FFFFFF',
    stopDrafts: parsePaletteStops('0,000000|255,FFFFFF'),
    available: false,
  };
}

function buildPaletteCards(state: PageState, kind: 'saved' | 'builtin')
{
  if (kind === 'saved')
  {
    return state.savedPalettes.map((entry) => ({
      entryId: getSavedEntryId(entry.id),
      kind: 'saved',
      title: entry.displayName,
      key: `${SavedPalettePrefix}${entry.id}`,
      summary: `${parsePaletteStops(entry.stops).length} stop${parsePaletteStops(entry.stops).length === 1 ? '' : 's'} · Editable stopped palette`,
      preview: buildGradient(entry.stops),
      curated: state.curation.curatedSavedPaletteIds.includes(entry.id),
    } satisfies PaletteCardView));
  }

  return state.builtInPalettes.map((entry) => ({
    entryId: getBuiltInEntryId(entry.id),
    kind: 'builtin',
    title: entry.displayName,
    key: entry.id,
    summary: entry.parameters.length === 0 ? 'Animated palette catalog entry' : `${entry.parameters.length} runtime parameter${entry.parameters.length === 1 ? '' : 's'}`,
    preview: 'linear-gradient(90deg, #1d4ed8, #14b8a6, #f59e0b, #ef4444)',
    curated: state.curation.curatedBuiltInPaletteIds.includes(entry.id),
  } satisfies PaletteCardView));
}

function buildReadonlyPalette(entry: PaletteCatalogEntry, curated: boolean): PaletteReadonlyState
{
  return {
    name: entry.displayName,
    key: entry.id,
    preview: 'linear-gradient(90deg, #1d4ed8, #14b8a6, #f59e0b, #ef4444)',
    summary: entry.parameters.length === 0 ? 'Animated palette with no exposed runtime parameters.' : `${entry.parameters.length} runtime parameter${entry.parameters.length === 1 ? '' : 's'}.`,
    curated,
    parameters: entry.parameters,
  };
}

function buildEditorState(state: PageState): PaletteEditorState
{
  if (state.draft)
  {
    return {
      mode: 'draft',
      title: state.draftMode === 'create' ? 'New palette' : state.draft.displayName || state.draft.id || 'Palette',
      subtitle: state.draftMode === 'create' ? 'Define the stop list and save a new stopped palette record.' : 'Edit the saved stopped palette and curation state together.',
      stateLabel: state.draftMode === 'create' ? 'New draft' : 'Saved palette',
      stateTone: state.draftMode === 'create' ? 'draft' : 'saved',
      draft: state.draft,
      readonlyPalette: null,
      canDelete: state.draftMode === 'edit',
    };
  }

  if (state.selectedKey?.startsWith('builtin:'))
  {
    const selected = state.builtInPalettes.find((entry) => getBuiltInEntryId(entry.id) === state.selectedKey) ?? null;
    return {
      mode: selected ? 'readonly' : 'empty',
      title: selected?.displayName ?? 'Select a palette',
      subtitle: selected ? 'Animated catalog entries stay read-only, but you can curate them here.' : 'Choose a saved or animated entry, or start a new draft.',
      stateLabel: selected ? 'Animated palette' : 'Empty',
      stateTone: selected ? 'saved' : 'empty',
      draft: null,
      readonlyPalette: selected ? buildReadonlyPalette(selected, state.curation.curatedBuiltInPaletteIds.includes(selected.id)) : null,
      canDelete: false,
    };
  }

  return {
    mode: 'empty',
    title: 'Select a palette',
    subtitle: 'Choose a saved or animated entry, or start a new draft.',
    stateLabel: 'Empty',
    stateTone: 'empty',
    draft: null,
    readonlyPalette: null,
    canDelete: false,
  };
}

async function mountPalettesPage(root: HTMLElement)
{
  const api = await createApi();
  const savedList = root.querySelector('[data-region="saved-list"]') as HTMLElement & { setState: (state: unknown) => void; };
  const builtInList = root.querySelector('[data-region="builtin-list"]') as HTMLElement & { setState: (state: unknown) => void; };
  const editor = root.querySelector('[data-region="editor"]') as HTMLElement & { setState: (state: unknown) => void; };
  const createButton = root.querySelector('[data-action="start-create"]') as HTMLButtonElement;
  const refreshButton = root.querySelector('[data-action="refresh"]') as HTMLButtonElement;
  const savedSummary = root.querySelector('[data-summary="saved"]') as HTMLElement;
  const builtInSummary = root.querySelector('[data-summary="builtin"]') as HTMLElement;
  const availableSummary = root.querySelector('[data-summary="available"]') as HTMLElement;
  const noticeBanner = root.querySelector('[data-banner="notice"]') as HTMLElement;
  const errorBanner = root.querySelector('[data-banner="error"]') as HTMLElement;
  const inspectorTitle = root.querySelector('[data-inspector="title"]') as HTMLElement;
  const inspectorSubtitle = root.querySelector('[data-inspector="subtitle"]') as HTMLElement;
  const stateChip = root.querySelector('[data-inspector="state-chip"]') as HTMLElement;

  const store = createStore<PageState>({
    savedPalettes: [],
    builtInPalettes: [],
    curation: createDefaultCuration(),
    status: 'loading',
    selectedKey: null,
    draft: null,
    baseline: null,
    draftMode: null,
    activeTab: 'saved',
    error: null,
    notice: null,
  });

  async function load(options: {
    preferredKey?: string | null;
    draftMode?: 'create' | 'edit' | null;
    notice?: string | null;
  } = {})
  {
    const current = store.get();
    store.update((state) => ({
      ...state,
      status: 'loading',
      error: null,
      notice: options.notice ?? state.notice,
    }));

    try
    {
      const [catalogResponse, savedKeysResponse, curationResponse] = await Promise.all([
        api.getPaletteCatalog(),
        api.getPresetKeys({ startsWith: SavedPalettePrefix }),
        api.getPresetValue({ presetKey: PaletteCurationKey }),
      ]);

      const savedPalettes = (await Promise.all(savedKeysResponse.keys.map(async (presetKey) => {
        const response = await api.getPresetValue({ presetKey });
        if (!response.found || response.value === null)
        {
          return null;
        }

        const parsed = JSON.parse(response.value) as StoppedPaletteRecord;
        return {
          id: parsed.id || presetKey.slice(SavedPalettePrefix.length),
          displayName: parsed.displayName,
          stops: parsed.stops,
        } satisfies SavedPaletteEntry;
      }))).filter((entry): entry is SavedPaletteEntry => entry !== null).sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));

      const curation = curationResponse.found && curationResponse.value
        ? {
          ...createDefaultCuration(),
          ...(JSON.parse(curationResponse.value) as PaletteCurationRecord),
        }
        : createDefaultCuration();

      const preferredKey = options.preferredKey !== undefined ? options.preferredKey : current.selectedKey;
      const selectedSaved = preferredKey?.startsWith('saved:')
        ? savedPalettes.find((entry) => getSavedEntryId(entry.id) === preferredKey) ?? null
        : null;
      const nextDraftMode = options.draftMode !== undefined ? options.draftMode : selectedSaved ? 'edit' : null;

      store.set({
        savedPalettes,
        builtInPalettes: [...catalogResponse.palettes].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)),
        curation,
        status: 'ready',
        selectedKey: preferredKey ?? null,
        draft: nextDraftMode === 'edit' && selectedSaved ? buildDraftFromSaved(selectedSaved, curation) : null,
        baseline: nextDraftMode === 'edit' && selectedSaved ? buildDraftFromSaved(selectedSaved, curation) : null,
        draftMode: nextDraftMode,
        activeTab: preferredKey?.startsWith('builtin:') ? 'builtin' : 'saved',
        error: null,
        notice: options.notice ?? null,
      });
    }
    catch (error)
    {
      store.update((state) => ({
        ...state,
        status: 'error',
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  async function saveCuration(curation: PaletteCurationRecord)
  {
    await api.setPresetValue({
      key: PaletteCurationKey,
      value: JSON.stringify(curation, null, 2),
    });
  }

  async function savePalette()
  {
    const current = store.get();
    if (!current.draft)
    {
      return;
    }

    if (current.draft.displayName.trim().length === 0)
    {
      store.update((state) => ({
        ...state,
        error: 'Palette name is required.',
      }));
      return;
    }

    try
    {
      const nextId = current.draft.id.trim().length > 0 ? current.draft.id.trim() : suggestPaletteId(current.draft.displayName, current.savedPalettes);
      const record = buildPaletteRecord({
        ...current.draft,
        id: nextId,
      });
      const nextCuration = {
        schemaVersion: 1,
        curatedSavedPaletteIds: [...new Set(current.curation.curatedSavedPaletteIds.filter((id) => id !== current.baseline?.id))],
        curatedBuiltInPaletteIds: current.curation.curatedBuiltInPaletteIds,
      } satisfies PaletteCurationRecord;
      if (current.draft.available)
      {
        nextCuration.curatedSavedPaletteIds = [...new Set([...nextCuration.curatedSavedPaletteIds, nextId])].sort((left, right) => left.localeCompare(right));
      }

      await api.setPresetValue({
        key: `${SavedPalettePrefix}${nextId}`,
        value: JSON.stringify(record, null, 2),
      });
      if (current.baseline?.id && current.baseline.id !== nextId)
      {
        await api.removePresetValue({ key: `${SavedPalettePrefix}${current.baseline.id}` });
      }
      await saveCuration(nextCuration);
      await load({ preferredKey: getSavedEntryId(nextId), draftMode: 'edit', notice: `Saved ${record.displayName}.` });
    }
    catch (error)
    {
      store.update((state) => ({
        ...state,
        status: 'error',
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  async function deletePalette()
  {
    const current = store.get();
    if (!current.draft || current.draftMode !== 'edit' || current.baseline === null)
    {
      return;
    }

    try
    {
      await api.removePresetValue({ key: `${SavedPalettePrefix}${current.baseline.id}` });
      const nextCuration = {
        ...current.curation,
        curatedSavedPaletteIds: current.curation.curatedSavedPaletteIds.filter((id) => id !== current.baseline?.id),
      };
      await saveCuration(nextCuration);
      await load({ preferredKey: null, draftMode: null, notice: `Deleted ${current.baseline.displayName}.` });
    }
    catch (error)
    {
      store.update((state) => ({
        ...state,
        status: 'error',
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  store.subscribe((state) => {
    const savedCards = buildPaletteCards(state, 'saved');
    const builtInCards = buildPaletteCards(state, 'builtin');
    const editorState = buildEditorState(state);

    savedList.setState({
      items: savedCards,
      selectedEntryId: state.selectedKey,
      emptyMessage: state.status === 'loading' ? 'Loading saved palettes…' : 'No saved palettes yet.',
    });
    builtInList.setState({
      items: builtInCards,
      selectedEntryId: state.selectedKey,
      emptyMessage: state.status === 'loading' ? 'Loading animated palettes…' : 'No animated palettes are available.',
    });
    editor.setState(editorState);
    savedSummary.textContent = String(state.savedPalettes.length);
    builtInSummary.textContent = String(state.builtInPalettes.length);
    availableSummary.textContent = String(state.curation.curatedSavedPaletteIds.length + state.curation.curatedBuiltInPaletteIds.length);
    inspectorTitle.textContent = editorState.title;
    inspectorSubtitle.textContent = editorState.subtitle;
    stateChip.textContent = editorState.stateLabel;
    stateChip.dataset.tone = editorState.stateTone;
    noticeBanner.textContent = state.notice ?? '';
    noticeBanner.hidden = !state.notice;
    errorBanner.textContent = state.error ?? '';
    errorBanner.hidden = !state.error;
    root.hidden = false;
  });

  createButton.addEventListener('click', () => {
    const draft = createDraft(store.get().savedPalettes);
    store.update((state) => ({
      ...state,
      selectedKey: null,
      draft,
      baseline: cloneDraft(draft),
      draftMode: 'create',
      activeTab: 'saved',
      error: null,
      notice: 'Draft started.',
    }));
  });

  refreshButton.addEventListener('click', () => {
    void load({ preferredKey: store.get().selectedKey });
  });

  const handleSelection = (entryId: string) => {
    const state = store.get();
    if (entryId.startsWith('saved:'))
    {
      const selected = state.savedPalettes.find((entry) => getSavedEntryId(entry.id) === entryId) ?? null;
      if (!selected)
      {
        return;
      }
      const draft = buildDraftFromSaved(selected, state.curation);
      store.update((current) => ({
        ...current,
        selectedKey: entryId,
        draft,
        baseline: cloneDraft(draft),
        draftMode: 'edit',
        activeTab: 'saved',
        error: null,
        notice: null,
      }));
      return;
    }

    store.update((current) => ({
      ...current,
      selectedKey: entryId,
      draft: null,
      baseline: null,
      draftMode: null,
      activeTab: 'builtin',
      error: null,
      notice: null,
    }));
  };

  savedList.addEventListener('item-select', (event) => {
    handleSelection((event as CustomEvent<{ entryId: string; }>).detail.entryId);
  });

  builtInList.addEventListener('item-select', (event) => {
    handleSelection((event as CustomEvent<{ entryId: string; }>).detail.entryId);
  });

  editor.addEventListener('draft-patch', (event) => {
    const detail = (event as CustomEvent<{ key: string; value: string | boolean; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        [detail.key]: detail.key === 'available' ? Boolean(detail.value) : String(detail.value),
      } : null,
      error: null,
      notice: null,
    }));
  });

  editor.addEventListener('add-stop', () => {
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }

      const nextStops = [...state.draft.stopDrafts, { index: 255, color: 'FFFFFF' }].sort((left, right) => left.index - right.index);
      return {
        ...state,
        draft: {
          ...state.draft,
          stopDrafts: nextStops,
          stops: serializePaletteStops(nextStops),
        },
        error: null,
        notice: null,
      };
    });
  });

  editor.addEventListener('stop-patch', (event) => {
    const detail = (event as CustomEvent<{ index: number; key: 'index' | 'color'; value: string | number; }>).detail;
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }

      const nextStops = state.draft.stopDrafts.map((stop, index) => index === detail.index
        ? {
          ...stop,
          [detail.key]: detail.key === 'index' ? Math.max(0, Math.min(255, Number(detail.value) || 0)) : normalizeColor(String(detail.value)),
        }
        : stop).sort((left, right) => left.index - right.index);

      return {
        ...state,
        draft: {
          ...state.draft,
          stopDrafts: nextStops,
          stops: serializePaletteStops(nextStops),
        },
        error: null,
        notice: null,
      };
    });
  });

  editor.addEventListener('remove-stop', (event) => {
    const detail = (event as CustomEvent<{ index: number; }>).detail;
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }

      const nextStops = state.draft.stopDrafts.filter((_, index) => index !== detail.index);
      return {
        ...state,
        draft: {
          ...state.draft,
          stopDrafts: nextStops,
          stops: serializePaletteStops(nextStops),
        },
      };
    });
  });

  editor.addEventListener('save', () => {
    void savePalette();
  });

  editor.addEventListener('delete', () => {
    void deletePalette();
  });

  editor.addEventListener('reset', () => {
    store.update((state) => ({
      ...state,
      draft: state.baseline ? cloneDraft(state.baseline) : null,
      error: null,
      notice: null,
    }));
  });

  editor.addEventListener('duplicate', () => {
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }

      const duplicate = cloneDraft(state.draft);
      duplicate.id = '';
      duplicate.displayName = `${state.draft.displayName || 'Palette'} Copy`;
      duplicate.available = false;
      return {
        ...state,
        selectedKey: null,
        draft: duplicate,
        baseline: cloneDraft(duplicate),
        draftMode: 'create',
        error: null,
        notice: 'Draft duplicated.',
      };
    });
  });

  editor.addEventListener('duplicate-readonly', () => {
    const selected = store.get().selectedKey;
    const builtIn = store.get().builtInPalettes.find((entry) => getBuiltInEntryId(entry.id) === selected) ?? null;
    if (!builtIn)
    {
      return;
    }

    const draft = createDraft(store.get().savedPalettes);
    draft.displayName = `${builtIn.displayName} Copy`;
    store.update((state) => ({
      ...state,
      selectedKey: null,
      draft,
      baseline: cloneDraft(draft),
      draftMode: 'create',
      activeTab: 'saved',
      error: null,
      notice: 'Animated palette copied into a new stopped-palette draft. Fill in the stop list before saving.',
    }));
  });

  editor.addEventListener('readonly-curation-change', (event) => {
    const detail = (event as CustomEvent<{ curated: boolean; }>).detail;
    const selectedKey = store.get().selectedKey;
    const selectedId = selectedKey?.startsWith('builtin:') ? selectedKey.slice('builtin:'.length) : '';
    if (!selectedId)
    {
      return;
    }

    const nextCuration = {
      ...store.get().curation,
      curatedBuiltInPaletteIds: detail.curated
        ? [...new Set([...store.get().curation.curatedBuiltInPaletteIds, selectedId])].sort((left, right) => left.localeCompare(right))
        : store.get().curation.curatedBuiltInPaletteIds.filter((id) => id !== selectedId),
    };

    store.update((state) => ({
      ...state,
      curation: nextCuration,
      notice: detail.curated ? 'Animated palette added to Home curation.' : 'Animated palette removed from Home curation.',
      error: null,
    }));
    void saveCuration(nextCuration).catch((error) => {
      store.update((state) => ({
        ...state,
        error: getErrorMessage(error),
        notice: null,
      }));
    });
  });

  await load();
}

if (typeof document !== 'undefined')
{
  const root = document.querySelector('[data-palettes-page]') as HTMLElement | null;
  if (root)
  {
    void mountPalettesPage(root);
  }
}