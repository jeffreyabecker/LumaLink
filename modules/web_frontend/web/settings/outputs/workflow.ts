import { createWorkflowStore } from '../../workflow';
import {
  buildOutputPayload,
  createDraftForCapability,
  ensureDraftIdentity,
} from '@modules/web_frontend/settings/outputs/drafts';
import {
  getCapabilityTitle,
  projectCapabilityFields,
} from '@modules/web_frontend/settings/outputs/capabilities';
import {
  createEmptyOutputManagementViewModel,
} from '@modules/web_frontend/settings/outputs/viewModel';
import {
  removeOutputDefinition,
  saveOutputDefinition,
} from '@modules/web_frontend/settings/outputs/commands';
import {
  loadOutputManagementSnapshot,
} from '@modules/web_frontend/settings/outputs/snapshot';

function findOutputCapabilityCard(snapshot, type)
{
  const source = Array.isArray(snapshot?.viewModel?.capabilityCards)
    ? snapshot.viewModel.capabilityCards
    : Array.isArray(snapshot?.capabilityCards)
      ? snapshot.capabilityCards
      : [];

  return source.find((card) => card?.type === String(type || '').trim()) ?? null;
}

function getSelectedOutputEntry(snapshot, selectionKey)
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

function resolveDraftCapabilityType(draft = {})
{
  return String(draft?.type || '').trim();
}

function resolvePreferredOutputCapabilityCard(snapshot, preferredType = '')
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

function createDraftForCapabilityCard(snapshot, card, seed = null)
{
  if (!card?.capability)
  {
    return null;
  }

  const existingOutputs = Array.isArray(snapshot?.viewModel?.outputs) ? snapshot.viewModel.outputs : [];
  return ensureDraftIdentity(card.capability, createDraftForCapability(card.capability, seed), existingOutputs);
}

export function createOutputManagementStore(api, options = {})
{
  return createWorkflowStore({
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
      return createDraftForCapabilityCard(snapshot, card, seed);
    },
    rebaseCreateDraft: ({ draft, snapshot }) => {
      const card = resolvePreferredOutputCapabilityCard(snapshot, resolveDraftCapabilityType(draft));
      return createDraftForCapabilityCard(snapshot, card, draft);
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
      const nextId = String(payload.id || draft?.id || '').trim();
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