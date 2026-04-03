import { createManagementWorkflowController } from '@shell/management/workflowController.js';
import {
  readCachedSceneManagementSnapshot,
  writeCachedSceneManagementSnapshot,
} from '@modules/web_frontend/scenes/cache.js';
import {
  buildSceneManagementViewModel,
  buildSceneSpecFromDraft,
  createSceneDraft,
  createSceneDraftFromEntry,
} from '@modules/web_frontend/scenes/model.js';
import {
  deleteScene,
  loadSceneManagementSnapshot,
  saveScene,
  saveSceneCuration,
} from '@modules/web_frontend/scenes/service.js';

function uniqueSortedStrings(values = [])
{
  return [...new Set((values || []).map((value) => String(value || '').trim()).filter(Boolean))]
    .sort((left, right) => left.localeCompare(right));
}

function normalizeEffect(effect)
{
  const tags = Array.isArray(effect?.tags)
    ? effect.tags.map((tag) => String(tag || '').trim()).filter(Boolean)
    : [];

  return {
    ...effect,
    id: String(effect?.id || '').trim(),
    displayName: String(effect?.displayName || effect?.id || 'Unnamed Effect').trim(),
    description: String(effect?.description || '').trim(),
    tags,
    stageKind: tags.includes('overlay') ? 'filter' : 'source',
    parameters: Array.isArray(effect?.parameters) ? effect.parameters : [],
  };
}

function normalizeEffects(snapshot)
{
  return (Array.isArray(snapshot?.effects) ? snapshot.effects : [])
    .map((effect) => normalizeEffect(effect))
    .filter((effect) => effect.id)
    .sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));
}

function createEmptySceneCuration()
{
  return {
    schemaVersion: 1,
    curatedSceneIds: [],
  };
}

export function createEmptySceneManagementViewModel()
{
  return {
    savedScenes: [],
    savedCount: 0,
    curatedCount: 0,
    legacyCount: 0,
  };
}

function buildSelectionKey(sceneId)
{
  const normalized = String(sceneId || '').trim();
  return normalized ? `saved:${normalized}` : '';
}

function buildSceneManagementSnapshot(sceneSnapshot, effectSnapshot)
{
  const savedScenes = Array.isArray(sceneSnapshot?.savedScenes) ? sceneSnapshot.savedScenes : [];
  const curation = sceneSnapshot?.curation || createEmptySceneCuration();

  return {
    savedScenes,
    curation,
    issues: Array.isArray(sceneSnapshot?.issues) ? sceneSnapshot.issues : [],
    effects: normalizeEffects(effectSnapshot),
    viewModel: buildSceneManagementViewModel(savedScenes, curation),
  };
}

function buildCachedSceneManagementSnapshot(snapshot)
{
  if (!snapshot)
  {
    return null;
  }

  const savedScenes = Array.isArray(snapshot?.savedScenes) ? snapshot.savedScenes : [];
  const curation = snapshot?.curation || createEmptySceneCuration();

  return {
    savedScenes,
    curation,
    issues: [],
    effects: [],
    viewModel: buildSceneManagementViewModel(savedScenes, curation),
  };
}

export function getSelectedSceneEntry(snapshot, selectionKey)
{
  const key = String(selectionKey || '').trim();
  if (!key)
  {
    return null;
  }

  const entries = Array.isArray(snapshot?.viewModel?.savedScenes) ? snapshot.viewModel.savedScenes : [];
  return entries.find((entry) => entry?.entryId === key) ?? null;
}

function buildNextCuration(currentCuration, sceneId, curated, previousSceneId = '')
{
  const nextIds = new Set(uniqueSortedStrings(currentCuration?.curatedSceneIds));
  const normalizedSceneId = String(sceneId || '').trim();
  const normalizedPreviousId = String(previousSceneId || '').trim();

  if (normalizedPreviousId && normalizedPreviousId !== normalizedSceneId)
  {
    nextIds.delete(normalizedPreviousId);
  }

  if (curated && normalizedSceneId)
  {
    nextIds.add(normalizedSceneId);
  }
  else if (normalizedSceneId)
  {
    nextIds.delete(normalizedSceneId);
  }

  return {
    schemaVersion: 1,
    curatedSceneIds: [...nextIds].sort((left, right) => left.localeCompare(right)),
  };
}

export function createSceneManagementController(api, options = {})
{
  return createManagementWorkflowController({
    initialState: {
      viewModel: createEmptySceneManagementViewModel(),
      effects: [],
      issues: [],
    },
    readCache: () => buildCachedSceneManagementSnapshot(readCachedSceneManagementSnapshot()),
    writeCache: (snapshot) => writeCachedSceneManagementSnapshot({
      savedScenes: Array.isArray(snapshot?.savedScenes) ? snapshot.savedScenes : [],
      curation: snapshot?.curation || createEmptySceneCuration(),
    }),
    loadSnapshot: async () => {
      const [sceneSnapshot, effectSnapshot] = await Promise.all([
        loadSceneManagementSnapshot(api),
        api.getEffectCatalog(),
      ]);

      return buildSceneManagementSnapshot(sceneSnapshot, effectSnapshot);
    },
    getEntries: (snapshot) => snapshot?.viewModel?.savedScenes ?? [],
    getEntryKey: (entry) => entry?.entryId,
    deriveStatePatchFromSnapshot: ({ snapshot }) => ({
      viewModel: snapshot?.viewModel ?? createEmptySceneManagementViewModel(),
      effects: Array.isArray(snapshot?.effects) ? snapshot.effects : [],
      issues: Array.isArray(snapshot?.issues) ? snapshot.issues : [],
    }),
    createDraftForCreate: ({ payload }) => createSceneDraft(payload?.seed),
    rebaseCreateDraft: ({ draft }) => createSceneDraft(draft),
    createDraftForSelection: ({ entry }) => createSceneDraftFromEntry(entry),
    saveRecord: async ({ draft, selectedEntry, snapshot, state }) => {
      const spec = buildSceneSpecFromDraft(draft);
      const savedSpec = await saveScene(api, spec, {
        previousId: selectedEntry?.id || '',
        legacyId: selectedEntry?.source === 'legacy' ? selectedEntry.id : '',
      });

      await saveSceneCuration(
        api,
        buildNextCuration(snapshot?.curation, savedSpec.id, Boolean(draft?.curated), selectedEntry?.id || '')
      );

      return {
        selectionKey: buildSelectionKey(savedSpec.id),
        notice: state?.mode === 'edit'
          ? `Saved '${savedSpec.displayName}'.`
          : `Added '${savedSpec.displayName}'.`,
        invalidations: [{
          scope: 'scenes',
          reason: state?.mode === 'edit' ? 'saved' : 'created',
          keys: [savedSpec.id],
        }],
      };
    },
    deleteRecord: async ({ selectedEntry, snapshot }) => {
      if (!selectedEntry?.id)
      {
        throw new Error('Choose a Scene to remove.');
      }

      await deleteScene(api, selectedEntry.id, selectedEntry.source === 'legacy' ? selectedEntry.id : '');
      await saveSceneCuration(api, buildNextCuration(snapshot?.curation, selectedEntry.id, false));

      return {
        notice: `Removed '${selectedEntry.displayName || selectedEntry.id}'.`,
        invalidations: [{
          scope: 'scenes',
          reason: 'deleted',
          keys: [selectedEntry.id],
        }],
      };
    },
    invalidationChannel: options.invalidationChannel,
    invalidationFilter: {
      scopes: ['scenes'],
    },
  });
}