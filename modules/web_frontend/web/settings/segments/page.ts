import { createApi } from '@shell/api';
import type {
  ConfiguredRenderEffectStage,
  OutputDefinition,
  SegmentDefinition,
  SegmentState,
  SegmentsOverviewItem,
} from '@shell/api/generated-client';
import { createStore } from '@shell/store';

import './components';

import {
  type SegmentDraft,
  type SegmentEditorState,
  type SegmentListItemView,
} from './components';

const DefaultPaletteSource = '0,000000|255,FFFFFF';

interface PageState
{
  segments: SegmentsOverviewItem[];
  outputs: OutputDefinition[];
  status: 'loading' | 'ready' | 'error';
  selectedKey: string | null;
  draft: SegmentDraft | null;
  baseline: SegmentDraft | null;
  draftMode: 'create' | 'edit' | null;
  error: string | null;
  notice: string | null;
}

export function createSegmentDraft(outputs: OutputDefinition[])
{
  return {
    segmentKey: '',
    title: '',
    runs: outputs.length > 0 ? [{ outputKey: outputs[0].outputKey, pixelStart: 0, pixelLength: outputs[0].length }] : [],
    active: false,
    enabled: true,
    renderMode: 'effect',
    paletteSource: DefaultPaletteSource,
    effectId: '',
  } satisfies SegmentDraft;
}

function cloneDraft(draft: SegmentDraft): SegmentDraft
{
  return {
    ...draft,
    runs: draft.runs.map((run) => ({ ...run })),
  };
}

function buildDraftFromOverview(item: SegmentsOverviewItem): SegmentDraft
{
  const activeState = item.activeState;
  return {
    segmentKey: item.segment.segmentKey,
    title: item.segment.title,
    runs: item.segment.runs.map((run) => ({ ...run })),
    active: item.active,
    enabled: activeState?.enabled ?? true,
    renderMode: activeState?.renderMode ?? 'effect',
    paletteSource: activeState?.paletteSource || DefaultPaletteSource,
    effectId: activeState?.effectStages[0]?.effectId ?? '',
  };
}

function getSegmentDefinition(draft: SegmentDraft): SegmentDefinition
{
  return {
    segmentKey: draft.segmentKey.trim(),
    title: draft.title.trim(),
    runs: draft.runs
      .filter((run) => run.outputKey.trim().length > 0 && run.pixelLength > 0)
      .map((run) => ({
        outputKey: run.outputKey,
        pixelStart: Math.max(0, run.pixelStart),
        pixelLength: Math.max(1, run.pixelLength),
      })),
  };
}

function getStagePayload(effectId: string): ConfiguredRenderEffectStage[]
{
  return effectId.trim().length === 0
    ? []
    : [{ effectId: effectId.trim(), enabled: true, parameters: [] }];
}

function getListItems(state: PageState)
{
  return state.segments.map((item) => {
    const draft = state.selectedKey === item.segment.segmentKey ? state.draft : null;
    const active = draft ? draft.active : item.active;
    const runs = draft ? draft.runs : item.segment.runs;
    const pixelCount = runs.reduce((total, run) => total + run.pixelLength, 0);

    return {
      segmentKey: item.segment.segmentKey,
      title: item.segment.title,
      outputs: runs.map((run) => run.outputKey).join(', ') || 'No output binding',
      coverage: `${pixelCount} px`,
      active,
      activeSummary: active ? `Active · ${draft?.renderMode ?? item.activeState?.renderMode ?? 'effect'}` : 'Library only',
    } satisfies SegmentListItemView;
  });
}

function getEditorState(state: PageState)
{
  const pixelCount = state.draft?.runs.reduce((total, run) => total + run.pixelLength, 0) ?? 0;
  return {
    mode: state.draftMode ?? 'empty',
    draft: state.draft,
    outputs: state.outputs.map((output) => ({
      key: output.outputKey,
      title: output.title || output.outputKey,
      length: output.length,
    })),
    title: state.draftMode === 'create' ? 'New segment' : state.draft?.title || state.draft?.segmentKey || 'Select a segment',
    subtitle: state.draftMode === 'create' ? 'Define output runs, then decide whether the segment should be active immediately.' : 'Edit the segment definition and lightweight render assignment together.',
    summary: pixelCount > 0 ? `${state.draft?.runs.length ?? 0} run${state.draft?.runs.length === 1 ? '' : 's'} · ${pixelCount} px` : 'No output runs yet.',
    stateLabel: state.draftMode === 'create' ? 'New draft' : 'Saved definition',
    stateTone: state.draftMode === 'create' ? 'draft' : 'saved',
    canSave: Boolean(
      state.draft
      && state.draft.segmentKey.trim().length > 0
      && state.draft.title.trim().length > 0
      && state.draft.runs.length > 0
      && state.draft.runs.every((run) => run.outputKey.trim().length > 0 && run.pixelLength > 0)
    ),
    canDelete: state.draftMode === 'edit',
  } satisfies SegmentEditorState;
}

function getErrorMessage(error: unknown)
{
  return error instanceof Error ? error.message : String(error);
}

async function saveSegmentState(api: ReturnType<typeof createApi>, draft: SegmentDraft, wasActive: boolean)
{
  if (!draft.active)
  {
    if (wasActive)
    {
      await api.removeRenderingSegmentState({ segmentKey: draft.segmentKey });
    }
    return;
  }

  await api.upsertRenderingSegmentState({ segmentKey: draft.segmentKey });
  await api.setRenderingSegmentEnabled({ segmentKey: draft.segmentKey, enabled: draft.enabled });
  await api.setRenderingSegmentRenderMode({ segmentKey: draft.segmentKey, renderMode: draft.renderMode });
  await api.setRenderingSegmentPalette({
    segmentKey: draft.segmentKey,
    paletteSource: draft.paletteSource.trim() || DefaultPaletteSource,
    paletteParameters: [],
  });
  await api.replaceRenderingSegmentEffectStages({
    segmentKey: draft.segmentKey,
    effectStages: getStagePayload(draft.effectId),
  });
}

async function mountSegmentsPage(root: HTMLElement)
{
  const api = await createApi();
  const listElement = root.querySelector('[data-region="segments-list"]') as HTMLElement & { setState: (state: unknown) => void; };
  const editorElement = root.querySelector('[data-region="editor-surface"]') as HTMLElement & { setState: (state: unknown) => void; };
  const addButton = root.querySelector('[data-action="start-create"]') as HTMLButtonElement;
  const definedSummary = root.querySelector('[data-summary="defined"]') as HTMLElement;
  const activeSummary = root.querySelector('[data-summary="active"]') as HTMLElement;
  const inactiveSummary = root.querySelector('[data-summary="inactive"]') as HTMLElement;
  const noticeBanner = root.querySelector('[data-banner="notice"]') as HTMLElement;
  const errorBanner = root.querySelector('[data-banner="error"]') as HTMLElement;

  const store = createStore<PageState>({
    segments: [],
    outputs: [],
    status: 'loading',
    selectedKey: null,
    draft: null,
    baseline: null,
    draftMode: null,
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
      const [overviewResponse, outputsResponse] = await Promise.all([
        api.getRenderingSegmentsOverview(),
        api.getRenderingOutputs(),
      ]);
      const preferredKey = options.preferredKey !== undefined ? options.preferredKey : current.selectedKey;
      const selected = preferredKey
        ? overviewResponse.segments.find((item) => item.segment.segmentKey === preferredKey) ?? null
        : null;
      const draftMode = options.draftMode !== undefined ? options.draftMode : selected ? 'edit' : null;

      store.set({
        segments: overviewResponse.segments,
        outputs: outputsResponse.outputs,
        status: 'ready',
        selectedKey: preferredKey ?? null,
        draft: draftMode === 'edit' && selected ? buildDraftFromOverview(selected) : null,
        baseline: draftMode === 'edit' && selected ? buildDraftFromOverview(selected) : null,
        draftMode,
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

  async function saveSegment()
  {
    const state = store.get();
    if (!state.draft)
    {
      return;
    }

    try
    {
      const definition = getSegmentDefinition(state.draft);
      if (definition.segmentKey.length === 0 || definition.title.length === 0)
      {
        throw new Error('Segment title and key are required.');
      }
      if (definition.runs.length === 0)
      {
        throw new Error('Add at least one output run before saving.');
      }

      await api.addRenderingSegmentDefinition({ segment: definition });
      await saveSegmentState(api, { ...state.draft, segmentKey: definition.segmentKey, title: definition.title, runs: definition.runs }, state.baseline?.active ?? false);
      await load({ preferredKey: definition.segmentKey, draftMode: 'edit', notice: `Saved ${definition.title}.` });
    }
    catch (error)
    {
      store.update((current) => ({
        ...current,
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  async function deleteSegment()
  {
    const state = store.get();
    if (!state.draft || state.draftMode !== 'edit')
    {
      return;
    }

    try
    {
      if (state.baseline?.active)
      {
        await api.removeRenderingSegmentState({ segmentKey: state.draft.segmentKey });
      }
      await api.removeRenderingSegmentDefinition({ segmentKey: state.draft.segmentKey });
      await load({ preferredKey: null, draftMode: null, notice: `Deleted ${state.draft.title || state.draft.segmentKey}.` });
    }
    catch (error)
    {
      store.update((current) => ({
        ...current,
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  store.subscribe((state) => {
    const activeCount = getListItems(state).filter((item) => item.active).length;
    listElement.setState({
      items: getListItems(state),
      selectedKey: state.selectedKey,
      emptyMessage: state.status === 'loading' ? 'Loading segments…' : 'No segments are configured yet.',
    });
    editorElement.setState(getEditorState(state));
    definedSummary.textContent = String(state.segments.length);
    activeSummary.textContent = String(activeCount);
    inactiveSummary.textContent = String(Math.max(0, state.segments.length - activeCount));
    noticeBanner.textContent = state.notice ?? '';
    noticeBanner.hidden = !state.notice;
    errorBanner.textContent = state.error ?? '';
    errorBanner.hidden = !state.error;
    root.hidden = false;
  });

  addButton.addEventListener('click', () => {
    const draft = createSegmentDraft(store.get().outputs);
    store.update((state) => ({
      ...state,
      selectedKey: null,
      draft,
      baseline: cloneDraft(draft),
      draftMode: 'create',
      error: null,
      notice: 'Draft started.',
    }));
  });

  listElement.addEventListener('item-select', (event) => {
    const detail = (event as CustomEvent<{ key: string; }>).detail;
    const selected = store.get().segments.find((item) => item.segment.segmentKey === detail.key) ?? null;
    if (!selected)
    {
      return;
    }
    const draft = buildDraftFromOverview(selected);
    store.update((state) => ({
      ...state,
      selectedKey: detail.key,
      draft,
      baseline: cloneDraft(draft),
      draftMode: 'edit',
      error: null,
      notice: null,
    }));
  });

  listElement.addEventListener('item-active-toggle', (event) => {
    const detail = (event as CustomEvent<{ key: string; active: boolean; }>).detail;
    const selected = store.get().segments.find((item) => item.segment.segmentKey === detail.key) ?? null;
    if (!selected)
    {
      return;
    }
    const draft = buildDraftFromOverview(selected);
    draft.active = detail.active;
    store.update((state) => ({
      ...state,
      selectedKey: detail.key,
      draft,
      baseline: state.selectedKey === detail.key && state.baseline ? state.baseline : cloneDraft(buildDraftFromOverview(selected)),
      draftMode: 'edit',
      error: null,
      notice: detail.active ? 'Segment marked active in the draft.' : 'Segment marked inactive in the draft.',
    }));
  });

  editorElement.addEventListener('draft-patch', (event) => {
    const detail = (event as CustomEvent<{ key: keyof SegmentDraft; value: string | boolean; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        [detail.key]: typeof detail.value === 'boolean' ? detail.value : String(detail.value),
      } : null,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('add-run', () => {
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }
      const firstOutput = state.outputs[0]?.outputKey ?? '';
      return {
        ...state,
        draft: {
          ...state.draft,
          runs: [...state.draft.runs, { outputKey: firstOutput, pixelStart: 0, pixelLength: 1 }],
        },
      };
    });
  });

  editorElement.addEventListener('run-patch', (event) => {
    const detail = (event as CustomEvent<{ index: number; key: 'outputKey' | 'pixelStart' | 'pixelLength'; value: string | number; }>).detail;
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }
      return {
        ...state,
        draft: {
          ...state.draft,
          runs: state.draft.runs.map((run, index) => index === detail.index
            ? {
              ...run,
              [detail.key]: detail.key === 'outputKey' ? String(detail.value) : Math.max(detail.key === 'pixelLength' ? 1 : 0, Number(detail.value) || 0),
            }
            : run),
        },
      };
    });
  });

  editorElement.addEventListener('remove-run', (event) => {
    const detail = (event as CustomEvent<{ index: number; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        runs: state.draft.runs.filter((_, index) => index !== detail.index),
      } : null,
    }));
  });

  editorElement.addEventListener('save', () => {
    void saveSegment();
  });

  editorElement.addEventListener('delete', () => {
    void deleteSegment();
  });

  editorElement.addEventListener('reset', () => {
    store.update((state) => ({
      ...state,
      draft: state.baseline ? cloneDraft(state.baseline) : null,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('duplicate', () => {
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }

      const duplicate = cloneDraft(state.draft);
      duplicate.segmentKey = '';
      duplicate.title = `${state.draft.title || 'Segment'} Copy`;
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

  await load();
}

if (typeof document !== 'undefined')
{
  const root = document.querySelector('[data-segments-page]') as HTMLElement | null;
  if (root)
  {
    void mountSegmentsPage(root);
  }
}