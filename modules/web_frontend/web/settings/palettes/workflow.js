import { createManagementWorkflowController } from '@shell/management/workflowController.js';
import {
  readCachedPaletteManagementSnapshot,
  writeCachedPaletteManagementSnapshot,
} from '@modules/web_frontend/palettes/cache.js';
import {
  buildPaletteManagementViewModel,
  buildStoppedPaletteRecordPayload,
  createStoppedPaletteDraft,
  createStoppedPaletteDraftFromEntry,
  suggestStoppedPaletteId,
} from '@modules/web_frontend/palettes/model.js';
import {
  deleteStoppedPalette,
  loadPaletteManagementSnapshot,
  savePaletteCuration,
  saveStoppedPalette,
} from '@modules/web_frontend/palettes/service.js';

function uniqueSortedStrings(values = [])
{
  return [...new Set((values || []).map((value) => String(value || '').trim()).filter(Boolean))]
    .sort((left, right) => left.localeCompare(right));
}

function createEmptyPaletteCuration()
{
  return {
    schemaVersion: 1,
    curatedSavedPaletteIds: [],
    curatedBuiltInPaletteIds: [],
  };
}

export function createEmptyPaletteManagementViewModel()
{
  return {
    savedPalettes: [],
    builtInPalettes: [],
    savedCount: 0,
    builtInCount: 0,
    curatedSavedCount: 0,
    curatedBuiltInCount: 0,
    curatedCount: 0,
  };
}

function buildPaletteManagementSnapshot(snapshot)
{
  const savedPalettes = Array.isArray(snapshot?.savedPalettes) ? snapshot.savedPalettes : [];
  const builtInPalettes = Array.isArray(snapshot?.builtInPalettes) ? snapshot.builtInPalettes : [];
  const curation = snapshot?.curation || createEmptyPaletteCuration();

  return {
    savedPalettes,
    builtInPalettes,
    curation,
    issues: Array.isArray(snapshot?.issues) ? snapshot.issues : [],
    viewModel: buildPaletteManagementViewModel(savedPalettes, builtInPalettes, curation),
  };
}

function buildCachedPaletteManagementSnapshot(snapshot)
{
  if (!snapshot)
  {
    return null;
  }

  const savedPalettes = Array.isArray(snapshot?.savedPalettes) ? snapshot.savedPalettes : [];
  const curation = snapshot?.curation || createEmptyPaletteCuration();

  return {
    savedPalettes,
    builtInPalettes: [],
    curation,
    issues: [],
    viewModel: buildPaletteManagementViewModel(savedPalettes, [], curation),
  };
}

export function getSelectedPaletteEntry(snapshot, selectionKey)
{
  const key = String(selectionKey || '').trim();
  if (!key)
  {
    return null;
  }

  const savedPalettes = Array.isArray(snapshot?.viewModel?.savedPalettes) ? snapshot.viewModel.savedPalettes : [];
  const builtInPalettes = Array.isArray(snapshot?.viewModel?.builtInPalettes) ? snapshot.viewModel.builtInPalettes : [];

  return savedPalettes.find((entry) => entry?.entryId === key)
    ?? builtInPalettes.find((entry) => entry?.entryId === key)
    ?? null;
}

export function buildNextPaletteCuration(currentCuration, entry, curated, previousSavedPaletteId = '')
{
  const nextSavedIds = new Set(uniqueSortedStrings(currentCuration?.curatedSavedPaletteIds));
  const nextBuiltInIds = new Set(uniqueSortedStrings(currentCuration?.curatedBuiltInPaletteIds));
  const entryKind = String(entry?.kind || '').trim();
  const entryId = String(entry?.id || '').trim();
  const previousSavedId = String(previousSavedPaletteId || '').trim();

  if (previousSavedId && previousSavedId !== entryId)
  {
    nextSavedIds.delete(previousSavedId);
  }

  if (entryKind === 'saved' && entryId)
  {
    if (curated)
    {
      nextSavedIds.add(entryId);
    }
    else
    {
      nextSavedIds.delete(entryId);
    }
  }

  if (entryKind === 'builtin' && entryId)
  {
    if (curated)
    {
      nextBuiltInIds.add(entryId);
    }
    else
    {
      nextBuiltInIds.delete(entryId);
    }
  }

  return {
    schemaVersion: 1,
    curatedSavedPaletteIds: [...nextSavedIds].sort((left, right) => left.localeCompare(right)),
    curatedBuiltInPaletteIds: [...nextBuiltInIds].sort((left, right) => left.localeCompare(right)),
  };
}

export function createPaletteManagementController(api)
{
  return createManagementWorkflowController({
    initialState: {
      viewModel: createEmptyPaletteManagementViewModel(),
      issues: [],
    },
    readCache: () => buildCachedPaletteManagementSnapshot(readCachedPaletteManagementSnapshot()),
    writeCache: (snapshot) => writeCachedPaletteManagementSnapshot({
      savedPalettes: Array.isArray(snapshot?.savedPalettes) ? snapshot.savedPalettes : [],
      curation: snapshot?.curation || createEmptyPaletteCuration(),
    }),
    loadSnapshot: async () => buildPaletteManagementSnapshot(await loadPaletteManagementSnapshot(api)),
    getEntries: (snapshot) => [
      ...(snapshot?.viewModel?.savedPalettes ?? []),
      ...(snapshot?.viewModel?.builtInPalettes ?? []),
    ],
    getEntryKey: (entry) => entry?.entryId,
    deriveSelectionMode: ({ entry }) => entry?.kind === 'builtin' ? 'readonly' : 'edit',
    deriveStatePatchFromSnapshot: ({ snapshot }) => ({
      viewModel: snapshot?.viewModel ?? createEmptyPaletteManagementViewModel(),
      issues: Array.isArray(snapshot?.issues) ? snapshot.issues : [],
    }),
    createDraftForCreate: ({ payload }) => createStoppedPaletteDraft(payload?.seed),
    rebaseCreateDraft: ({ draft }) => createStoppedPaletteDraft(draft),
    createDraftForSelection: ({ entry }) => entry?.kind === 'saved' ? createStoppedPaletteDraftFromEntry(entry) : null,
    saveRecord: async ({ draft, selectedEntry, snapshot, state }) => {
      const payload = buildStoppedPaletteRecordPayload(draft);
      const previousSavedId = selectedEntry?.kind === 'saved' ? selectedEntry.id : '';
      const nextSavedId = payload.id || suggestStoppedPaletteId(
        draft?.displayName,
        snapshot?.viewModel?.savedPalettes ?? [],
        previousSavedId
      );
      payload.id = nextSavedId;
      const savedRecord = await saveStoppedPalette(api, payload, previousSavedId);

      await savePaletteCuration(
        api,
        buildNextPaletteCuration(
          snapshot?.curation,
          { kind: 'saved', id: savedRecord.id },
          Boolean(draft?.curated),
          previousSavedId
        )
      );

      return {
        selectionKey: `saved:${savedRecord.id}`,
        notice: state?.mode === 'edit'
          ? `Saved '${savedRecord.displayName}'.`
          : `Added '${savedRecord.displayName}'.`,
      };
    },
    deleteRecord: async ({ selectedEntry, snapshot }) => {
      if (!selectedEntry?.id || selectedEntry?.kind !== 'saved')
      {
        throw new Error('Choose a saved palette to remove.');
      }

      await deleteStoppedPalette(api, selectedEntry.id);
      await savePaletteCuration(
        api,
        buildNextPaletteCuration(snapshot?.curation, selectedEntry, false)
      );

      return {
        notice: `Removed '${selectedEntry.displayName || selectedEntry.id}'.`,
      };
    },
  });
}
