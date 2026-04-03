import { createManagementWorkflowController } from '@shell/management/workflowController.js';
import {
  buildOutputPayload,
  createDraftForCapability,
  ensureDraftIdentity,
  getCapabilityTitle,
  projectCapabilityFields,
} from '@modules/web_frontend/settings/outputs/model.js';
import {
  loadOutputManagementSnapshot,
  removeOutputDefinition,
  saveOutputDefinition,
} from '@modules/web_frontend/settings/outputs/service.js';

export function createEmptyOutputManagementViewModel()
{
  return {
    stateVersion: 0,
    capabilityVersion: 0,
    hardwareStateVersion: 0,
    outputs: [],
    capabilityCards: [],
    supportedCount: 0,
    configuredCount: 0,
  };
}

export function findOutputCapabilityCard(snapshot, type)
{
  const source = Array.isArray(snapshot?.viewModel?.capabilityCards)
    ? snapshot.viewModel.capabilityCards
    : Array.isArray(snapshot?.capabilityCards)
      ? snapshot.capabilityCards
      : [];

  return source.find((card) => card?.type === String(type || '').trim()) ?? null;
}

export function getSelectedOutputEntry(snapshot, selectionKey)
{
  const key = String(selectionKey || '').trim();
  if (!key)
  {
    return null;
  }

  const outputs = Array.isArray(snapshot?.viewModel?.outputs)
    ? snapshot.viewModel.outputs
    : Array.isArray(snapshot?.outputs)
      ? snapshot.outputs
      : [];

  return outputs.find((entry) => entry?.key === key) ?? null;
}

export function resolveDraftCapabilityType(draft = {})
{
  return String(draft?.type || draft?.tp || draft?.drv || '').trim();
}

export function resolvePreferredOutputCapabilityCard(snapshot, preferredType = '')
{
  const preferred = findOutputCapabilityCard(snapshot, preferredType);
  if (preferred)
  {
    return preferred;
  }

  const capabilityCards = Array.isArray(snapshot?.viewModel?.capabilityCards)
    ? snapshot.viewModel.capabilityCards
    : [];

  return capabilityCards.find((card) => card?.availability?.status !== 'unsupported')
    ?? capabilityCards[0]
    ?? null;
}

export function buildCreateDraftForCapabilityCard(snapshot, card, seed = null)
{
  if (!card?.capability)
  {
    return null;
  }

  const existingOutputs = Array.isArray(snapshot?.viewModel?.outputs) ? snapshot.viewModel.outputs : [];
  return ensureDraftIdentity(card.capability, createDraftForCapability(card.capability, seed), existingOutputs);
}

export function createOutputManagementController(api, options = {})
{
  return createManagementWorkflowController({
    initialState: {
      viewModel: createEmptyOutputManagementViewModel(),
    },
    loadSnapshot: async () => loadOutputManagementSnapshot(api),
    getEntries: (snapshot) => snapshot?.viewModel?.outputs ?? [],
    getEntryKey: (entry) => entry?.key,
    deriveStatePatchFromSnapshot: ({ snapshot }) => ({
      viewModel: snapshot?.viewModel ?? createEmptyOutputManagementViewModel(),
    }),
    createDraftForCreate: ({ snapshot, state, payload }) => {
      const preferredType = payload?.type
        ?? resolveDraftCapabilityType(payload?.seed)
        ?? resolveDraftCapabilityType(state?.draft)
        ?? '';
      const card = resolvePreferredOutputCapabilityCard(snapshot, preferredType);
      const seed = payload?.seed && typeof payload.seed === 'object' ? payload.seed : null;
      return buildCreateDraftForCapabilityCard(snapshot, card, seed);
    },
    rebaseCreateDraft: ({ draft, snapshot }) => {
      const card = resolvePreferredOutputCapabilityCard(snapshot, resolveDraftCapabilityType(draft));
      return buildCreateDraftForCapabilityCard(snapshot, card, draft);
    },
    createDraftForSelection: ({ entry, snapshot }) => {
      if (!entry?.capability)
      {
        return null;
      }

      const existingOutputs = Array.isArray(snapshot?.viewModel?.outputs) ? snapshot.viewModel.outputs : [];
      return ensureDraftIdentity(entry.capability, createDraftForCapability(entry.capability, entry.output), existingOutputs);
    },
    saveRecord: async ({ draft, snapshot, state }) => {
      const card = resolvePreferredOutputCapabilityCard(snapshot, resolveDraftCapabilityType(draft));
      if (!card?.capability)
      {
        throw new Error('Choose an output type before saving.');
      }

      const payload = buildOutputPayload(projectCapabilityFields(card.capability), draft ?? {});
      const nextId = String(payload.id || payload.outputKey || draft?.id || '').trim();
      payload.title = String(draft?.title || nextId || getCapabilityTitle(card.capability)).trim();

      await saveOutputDefinition(api, payload);

      return {
        selectionKey: nextId,
        notice: state?.mode === 'edit'
          ? `Saved '${payload.title}'.`
          : `Added '${payload.title}'.`,
        invalidations: [{
          scope: 'outputs',
          reason: state?.mode === 'edit' ? 'saved' : 'created',
          keys: [nextId],
        }],
      };
    },
    deleteRecord: async ({ selectedEntry }) => {
      if (!selectedEntry?.key)
      {
        throw new Error('Choose an output to remove.');
      }

      await removeOutputDefinition(api, selectedEntry.key);

      return {
        notice: `Removed '${selectedEntry.title || selectedEntry.key}'.`,
        invalidations: [{
          scope: 'outputs',
          reason: 'deleted',
          keys: [selectedEntry.key],
        }],
      };
    },
    invalidationChannel: options.invalidationChannel,
    invalidationFilter: {
      scopes: ['outputs'],
    },
  });
}