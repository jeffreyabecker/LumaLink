import { createApi } from '@shell/api';
import type {
  HardwareSnapshotResponse,
  OutputCapability,
  OutputDefinition,
} from '@shell/api/generated-client';
import { createStore } from '@shell/store';

import {
  defineOutputsElements,
  type OutputEditorState,
  type OutputListItemView,
} from './components';
import { parseFieldValue, projectSchemaFields } from './schema-fields';

interface PageState {
  items: OutputDefinition[];
  capabilities: OutputCapability[];
  hardware: HardwareSnapshotResponse | null;
  status: 'loading' | 'ready' | 'error';
  selectedKey: string | null;
  draft: OutputDefinition | null;
  baseline: OutputDefinition | null;
  draftMode: 'create' | 'edit' | null;
  error: string | null;
  notice: string | null;
}

function cloneOutput(output: OutputDefinition)
{
  return {
    outputKey: output.outputKey,
    title: output.title,
    type: output.type,
    length: output.length,
    config: JSON.parse(JSON.stringify(output.config ?? {})) as Record<string, unknown>,
  } satisfies OutputDefinition;
}

function createDraft(type: string, capabilities: OutputCapability[])
{
  const capability = capabilities.find((entry) => entry.type === type) ?? null;
  const config = Object.fromEntries(projectSchemaFields(capability, {}).map((field) => [field.id, field.value]));

  return {
    outputKey: '',
    title: '',
    type,
    length: 1,
    config,
  } satisfies OutputDefinition;
}

function getCapability(state: PageState, type: string | null)
{
  return type ? state.capabilities.find((entry) => entry.type === type) ?? null : null;
}

function getAvailability(capability: OutputCapability | null, hardware: HardwareSnapshotResponse | null, outputKey: string | null)
{
  if (!capability)
  {
    return {
      label: 'Unknown type',
      tone: 'warning' as const,
      summary: 'The backend does not advertise this output type right now.',
    };
  }

  if (capability.resourceHints.length === 0)
  {
    return {
      label: 'Supported',
      tone: 'available' as const,
      summary: capability.description,
    };
  }

  if (!hardware)
  {
    return {
      label: 'Checking hardware',
      tone: 'neutral' as const,
      summary: capability.description,
    };
  }

  const missingPools: string[] = [];
  const exhaustedPools: string[] = [];

  for (const hint of capability.resourceHints)
  {
    const pool = hardware.resourcePools.find((entry) => entry.resourceType === hint);
    if (!pool)
    {
      missingPools.push(hint);
      continue;
    }

    const alreadyAllocated = outputKey !== null
      && hardware.allocations.some((allocation) => allocation.resourceType === hint && allocation.ownerKey === outputKey);

    if (!alreadyAllocated && pool.availableCount < 1)
    {
      exhaustedPools.push(hint);
    }
  }

  if (missingPools.length > 0 || exhaustedPools.length > 0)
  {
    return {
      label: 'Limited',
      tone: 'warning' as const,
      summary: [
        missingPools.length > 0 ? `Missing: ${missingPools.join(', ')}` : '',
        exhaustedPools.length > 0 ? `No free slots: ${exhaustedPools.join(', ')}` : '',
      ].filter(Boolean).join(' · '),
    };
  }

  return {
    label: 'Ready',
    tone: 'available' as const,
    summary: capability.resourceHints.join(', '),
  };
}

function getListItems(state: PageState)
{
  return state.items.map((item) => {
    const capability = getCapability(state, item.type);
    const availability = getAvailability(capability, state.hardware, item.outputKey);

    return {
      outputKey: item.outputKey,
      title: item.title || item.outputKey,
      meta: `${item.type} · ${item.length} px`,
      summary: availability.summary || capability?.description || 'No hardware detail available.',
      availabilityLabel: availability.label,
      availabilityTone: availability.tone,
    } satisfies OutputListItemView;
  });
}

function getEditorState(state: PageState)
{
  const capability = getCapability(state, state.draft?.type ?? null);
  const availability = getAvailability(capability, state.hardware, state.draft?.outputKey ?? state.selectedKey);
  const fields = state.draft ? projectSchemaFields(capability, state.draft.config) : [];
  const title = state.draftMode === 'create'
    ? 'New output'
    : state.draftMode === 'edit'
      ? (state.draft?.title || state.draft?.outputKey || 'Output')
      : 'Select an output';
  const subtitle = state.draftMode === 'create'
    ? 'Choose a supported type, fill in the required fields, then save.'
    : state.draftMode === 'edit'
      ? (availability.summary || capability?.description || 'Edit the selected output definition.')
      : 'Choose a configured output or start a new draft.';

  return {
    mode: state.draftMode ?? 'empty',
    draft: state.draft,
    capabilities: state.capabilities,
    capability,
    fields,
    title,
    subtitle,
    stateLabel: state.draftMode === 'create' ? 'New draft' : state.draftMode === 'edit' ? 'Saved' : 'Idle',
    stateTone: state.draftMode === 'create' ? 'draft' : 'saved',
    availabilityLabel: availability.label,
    availabilityTone: availability.tone,
    canSave: Boolean(
      state.draft
      && state.draft.type.trim().length > 0
      && state.draft.outputKey.trim().length > 0
      && state.draft.length > 0
      && state.status !== 'loading'
    ),
    canDelete: state.draftMode === 'edit',
  } satisfies OutputEditorState;
}

function getErrorMessage(error: unknown)
{
  return error instanceof Error ? error.message : String(error);
}

async function mountOutputsPage(root: HTMLElement)
{
  defineOutputsElements();

  const api = await createApi();
  const listElement = root.querySelector('[data-region="outputs-list"]') as HTMLElement & { setState: (state: unknown) => void; };
  const editorElement = root.querySelector('[data-region="editor-surface"]') as HTMLElement & { setState: (state: unknown) => void; };
  const addButton = root.querySelector('[data-action="start-create"]') as HTMLButtonElement;
  const configuredSummary = root.querySelector('[data-summary="configured"]') as HTMLElement;
  const supportedSummary = root.querySelector('[data-summary="supported"]') as HTMLElement;
  const readySummary = root.querySelector('[data-summary="ready"]') as HTMLElement;
  const noticeBanner = root.querySelector('[data-banner="notice"]') as HTMLElement;
  const errorBanner = root.querySelector('[data-banner="error"]') as HTMLElement;

  const store = createStore<PageState>({
    items: [],
    capabilities: [],
    hardware: null,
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
      const [outputsResponse, capabilitiesResponse, hardware] = await Promise.all([
        api.getRenderingOutputs(),
        api.getRenderingOutputCapabilities(),
        api.getSystemHardware(),
      ]);
      const selectedKeyCandidate = options.preferredKey !== undefined ? options.preferredKey : current.selectedKey;
      const selectedItem = selectedKeyCandidate
        ? outputsResponse.outputs.find((item) => item.outputKey === selectedKeyCandidate) ?? null
        : outputsResponse.outputs[0] ?? null;
      const draftMode = options.draftMode !== undefined
        ? options.draftMode
        : selectedItem
          ? 'edit'
          : null;

      store.set({
        items: outputsResponse.outputs,
        capabilities: capabilitiesResponse.capabilities,
        hardware,
        status: 'ready',
        selectedKey: selectedItem?.outputKey ?? null,
        draft: draftMode === 'edit' && selectedItem ? cloneOutput(selectedItem) : null,
        baseline: draftMode === 'edit' && selectedItem ? cloneOutput(selectedItem) : null,
        draftMode,
        error: null,
        notice: options.notice ?? null,
      });
    }
    catch (error)
    {
      store.set({
        ...current,
        status: 'error',
        error: getErrorMessage(error),
        notice: null,
      });
    }
  }

  async function saveOutput()
  {
    const { draft } = store.get();
    if (!draft)
    {
      return;
    }

    store.update((state) => ({ ...state, status: 'loading', error: null, notice: null }));

    try
    {
      await api.addRenderingOutput({ output: draft });
      await load({ preferredKey: draft.outputKey, draftMode: 'edit', notice: `Saved ${draft.title || draft.outputKey}.` });
    }
    catch (error)
    {
      store.update((state) => ({ ...state, status: 'error', error: getErrorMessage(error) }));
    }
  }

  async function deleteOutput()
  {
    const { draft, draftMode } = store.get();
    if (!draft || draftMode !== 'edit')
    {
      return;
    }

    store.update((state) => ({ ...state, status: 'loading', error: null, notice: null }));

    try
    {
      await api.removeRenderingOutput({ outputKey: draft.outputKey });
      await load({ preferredKey: null, draftMode: null, notice: `Deleted ${draft.title || draft.outputKey}.` });
    }
    catch (error)
    {
      store.update((state) => ({ ...state, status: 'error', error: getErrorMessage(error) }));
    }
  }

  store.subscribe((state) => {
    const readyCount = state.items.filter((item) => getAvailability(getCapability(state, item.type), state.hardware, item.outputKey).tone === 'available').length;
    listElement.setState({
      items: getListItems(state),
      selectedKey: state.selectedKey,
      emptyMessage: state.status === 'loading' ? 'Loading outputs…' : 'No outputs are configured yet.',
    });
    editorElement.setState(getEditorState(state));
    configuredSummary.textContent = String(state.items.length);
    supportedSummary.textContent = String(state.capabilities.length);
    readySummary.textContent = String(readyCount);
    noticeBanner.textContent = state.notice ?? '';
    noticeBanner.hidden = !state.notice;
    errorBanner.textContent = state.error ?? '';
    errorBanner.hidden = !state.error;
    root.hidden = false;
  });

  addButton.addEventListener('click', () => {
    const firstType = store.get().capabilities[0]?.type ?? '';
    if (firstType.length === 0)
    {
      store.update((state) => ({
        ...state,
        notice: null,
        error: 'No supported output types are available from the backend.',
      }));
      return;
    }

    const draft = createDraft(firstType, store.get().capabilities);
    store.update((state) => ({
      ...state,
      selectedKey: null,
      draft,
      baseline: cloneOutput(draft),
      draftMode: 'create',
      error: null,
      notice: 'Draft started.',
    }));
  });

  listElement.addEventListener('item-select', (event) => {
    const { key } = (event as CustomEvent<{ key: string; }>).detail;
    const item = store.get().items.find((entry) => entry.outputKey === key) ?? null;
    if (!item)
    {
      return;
    }

    store.update((state) => ({
      ...state,
      selectedKey: key,
      draft: cloneOutput(item),
      baseline: cloneOutput(item),
      draftMode: 'edit',
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('draft-patch', (event) => {
    const detail = (event as CustomEvent<{ key: string; fieldId?: string; value: string | boolean | number; }>).detail;
    const current = store.get();
    if (!current.draft)
    {
      return;
    }

    if (detail.key === 'config' && detail.fieldId)
    {
      const fields = projectSchemaFields(getCapability(current, current.draft.type), current.draft.config);
      const field = fields.find((entry) => entry.id === detail.fieldId) ?? null;
      if (!field)
      {
        return;
      }

      try
      {
        const value = parseFieldValue(field, detail.value as string | boolean);
        store.update((state) => ({
          ...state,
          draft: state.draft ? {
            ...state.draft,
            config: {
              ...state.draft.config,
              [detail.fieldId as string]: value,
            },
          } : null,
          error: null,
        }));
      }
      catch (error)
      {
        store.update((state) => ({
          ...state,
          error: getErrorMessage(error),
          notice: null,
        }));
      }

      return;
    }

    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        [detail.key]: detail.key === 'length' ? Math.max(1, Number(detail.value) || 1) : String(detail.value),
      } : null,
      error: null,
    }));
  });

  editorElement.addEventListener('type-change', (event) => {
    const { type } = (event as CustomEvent<{ type: string; }>).detail;
    const current = store.get();
    if (!current.draft)
    {
      return;
    }

    const nextDraft = createDraft(type, current.capabilities);
    nextDraft.outputKey = current.draft.outputKey;
    nextDraft.title = current.draft.title;
    nextDraft.length = current.draft.length;

    store.update((state) => ({
      ...state,
      draft: nextDraft,
      baseline: state.draftMode === 'create' ? cloneOutput(nextDraft) : state.baseline,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('save', () => {
    void saveOutput();
  });

  editorElement.addEventListener('delete', () => {
    void deleteOutput();
  });

  editorElement.addEventListener('reset', () => {
    store.update((state) => ({
      ...state,
      draft: state.baseline ? cloneOutput(state.baseline) : null,
      error: null,
      notice: null,
    }));
  });

  await load();
}

if (typeof document !== 'undefined')
{
  const root = document.querySelector('[data-outputs-page]') as HTMLElement | null;
  if (root)
  {
    void mountOutputsPage(root);
  }
}