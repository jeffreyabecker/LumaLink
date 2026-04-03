import { createManagementWorkflowController } from '@shell/management/workflowController.js';
import {
  buildSegmentDefinitionPayload,
  createSegmentDraft,
  createSegmentDraftFromEntry,
} from '@modules/web_frontend/segments/model.js';
import {
  loadSegmentManagementSnapshot,
  removeSegmentDefinition,
  saveSegmentDefinition,
} from '@modules/web_frontend/segments/service.js';

export function createEmptySegmentManagementViewModel()
{
  return {
    outputs: [],
    segments: [],
    totalCount: 0,
    activeCount: 0,
    inactiveCount: 0,
    pendingActivationCount: 0,
    hasPendingActivationChanges: false,
  };
}

export function getSelectedSegmentEntry(snapshot, selectionKey)
{
  const key = String(selectionKey || '').trim();
  if (!key)
  {
    return null;
  }

  const segments = Array.isArray(snapshot?.viewModel?.segments) ? snapshot.viewModel.segments : [];
  return segments.find((entry) => entry?.key === key) ?? null;
}

export function createSegmentManagementController(api)
{
  return createManagementWorkflowController({
    initialState: {
      viewModel: createEmptySegmentManagementViewModel(),
    },
    loadSnapshot: async () => loadSegmentManagementSnapshot(api),
    getEntries: (snapshot) => snapshot?.viewModel?.segments ?? [],
    getEntryKey: (entry) => entry?.key,
    deriveStatePatchFromSnapshot: ({ snapshot }) => ({
      viewModel: snapshot?.viewModel ?? createEmptySegmentManagementViewModel(),
    }),
    createDraftForCreate: ({ snapshot, payload }) => createSegmentDraft(snapshot?.viewModel?.outputs ?? [], payload?.seed),
    rebaseCreateDraft: ({ draft, snapshot }) => createSegmentDraft(snapshot?.viewModel?.outputs ?? [], draft),
    createDraftForSelection: ({ entry, snapshot }) => createSegmentDraftFromEntry(entry, snapshot?.viewModel?.outputs ?? []),
    saveRecord: async ({ draft, state }) => {
      const payload = buildSegmentDefinitionPayload(draft);
      await saveSegmentDefinition(api, payload);

      return {
        selectionKey: payload.segment.segmentKey,
        notice: state?.mode === 'edit'
          ? `Saved segment definition ${payload.segment.segmentKey}.`
          : `Added segment definition ${payload.segment.segmentKey}.`,
      };
    },
    deleteRecord: async ({ selectedEntry }) => {
      if (!selectedEntry?.key)
      {
        throw new Error('Choose a segment definition to remove.');
      }

      await removeSegmentDefinition(api, selectedEntry.key);

      return {
        notice: `Deleted segment definition ${selectedEntry.key}.`,
      };
    },
  });
}
