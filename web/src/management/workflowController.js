import { StateManager } from '../stateManager.js';
import {
  defaultManagementInvalidationChannel,
  publishManagementInvalidation,
  subscribeToManagementInvalidation,
} from './invalidation.js';

let workflowControllerSequence = 0;

function cloneValue(value)
{
  if (typeof globalThis.structuredClone === 'function')
  {
    return globalThis.structuredClone(value);
  }

  return JSON.parse(JSON.stringify(value));
}

function normalizeKey(value)
{
  return String(value || '').trim();
}

function formatErrorMessage(error, fallback)
{
  if (error instanceof Error && typeof error.message === 'string' && error.message.trim().length > 0)
  {
    return error.message.trim();
  }

  return fallback;
}

function createInitialWorkflowState(initialState = {})
{
  return {
    mode: 'empty',
    selectionKey: '',
    draft: null,
    snapshot: null,
    snapshotStatus: 'idle',
    notice: '',
    error: '',
    cache: {
      hydrated: false,
      source: 'none',
      wrote: false,
    },
    invalidation: {
      count: 0,
      last: null,
    },
    mutation: {
      saveStatus: 'idle',
      deleteStatus: 'idle',
    },
    ...initialState,
  };
}

function validateOptions(options)
{
  if (typeof options?.loadSnapshot !== 'function')
  {
    throw new TypeError('Management workflow controller requires loadSnapshot().');
  }

  if (typeof options?.getEntries !== 'function')
  {
    throw new TypeError('Management workflow controller requires getEntries().');
  }

  if (typeof options?.createDraftForCreate !== 'function')
  {
    throw new TypeError('Management workflow controller requires createDraftForCreate().');
  }

  if (typeof options?.createDraftForSelection !== 'function')
  {
    throw new TypeError('Management workflow controller requires createDraftForSelection().');
  }
}

function getEntries(options, snapshot)
{
  const entries = options.getEntries(snapshot);
  return Array.isArray(entries) ? entries : [];
}

function getEntryKey(options, entry)
{
  if (typeof options.getEntryKey === 'function')
  {
    return normalizeKey(options.getEntryKey(entry));
  }

  return normalizeKey(entry?.id ?? entry?.key);
}

function findEntryByKey(options, snapshot, selectionKey)
{
  const key = normalizeKey(selectionKey);
  if (!key)
  {
    return null;
  }

  return getEntries(options, snapshot).find((entry) => getEntryKey(options, entry) === key) ?? null;
}

function deriveSelectionMode(options, entry, snapshot, state)
{
  if (typeof options.deriveSelectionMode === 'function')
  {
    return normalizeKey(options.deriveSelectionMode({ entry, snapshot, state })) || 'edit';
  }

  return 'edit';
}

function deriveCreateDraft(options, snapshot, state, payload)
{
  const draft = options.createDraftForCreate({ snapshot, state, payload });
  return draft == null ? null : cloneValue(draft);
}

function deriveSelectionDraft(options, entry, snapshot, state, payload)
{
  const draft = options.createDraftForSelection({ entry, snapshot, state, payload });
  return draft == null ? null : cloneValue(draft);
}

function rebaseCreateDraft(options, draft, snapshot, state)
{
  if (typeof options.rebaseCreateDraft === 'function')
  {
    const rebasedDraft = options.rebaseCreateDraft({ draft, snapshot, state });
    return rebasedDraft == null ? null : cloneValue(rebasedDraft);
  }

  return draft == null ? deriveCreateDraft(options, snapshot, state) : cloneValue(draft);
}

function patchStateWithSnapshot(options, state, snapshot, metadata = {})
{
  const entries = getEntries(options, snapshot);
  const nextState = {
    ...state,
    snapshot,
    snapshotStatus: metadata.snapshotStatus ?? 'ready',
    error: metadata.clearError === false ? state.error : '',
    cache: {
      ...state.cache,
      hydrated: metadata.cacheHydrated ?? state.cache?.hydrated ?? false,
      source: metadata.cacheSource ?? state.cache?.source ?? 'none',
      wrote: metadata.cacheWrote ?? state.cache?.wrote ?? false,
    },
  };

  if (state.mode === 'create')
  {
    nextState.selectionKey = '';
    nextState.mode = 'create';
    nextState.draft = rebaseCreateDraft(options, state.draft, snapshot, state);
  }
  else
  {
    const selectedEntry = findEntryByKey(options, snapshot, state.selectionKey);
    if (selectedEntry)
    {
      nextState.selectionKey = getEntryKey(options, selectedEntry);
      nextState.mode = deriveSelectionMode(options, selectedEntry, snapshot, state);
      nextState.draft = deriveSelectionDraft(options, selectedEntry, snapshot, state);
    }
    else if (options.selectFirstEntry === true && entries.length > 0)
    {
      const firstEntry = entries[0];
      nextState.selectionKey = getEntryKey(options, firstEntry);
      nextState.mode = deriveSelectionMode(options, firstEntry, snapshot, state);
      nextState.draft = deriveSelectionDraft(options, firstEntry, snapshot, state);
    }
    else
    {
      nextState.selectionKey = '';
      nextState.mode = 'empty';
      nextState.draft = null;
    }
  }

  if (typeof options.deriveStatePatchFromSnapshot === 'function')
  {
    Object.assign(nextState, options.deriveStatePatchFromSnapshot({ snapshot, state: nextState, metadata }));
  }

  return nextState;
}

function buildActionContext(controller, options, state, payload)
{
  const selectedEntry = findEntryByKey(options, state.snapshot, state.selectionKey);
  return {
    controller,
    draft: state.draft == null ? null : cloneValue(state.draft),
    payload,
    selectedEntry,
    selectionKey: state.selectionKey,
    snapshot: state.snapshot,
    state,
  };
}

async function loadLiveSnapshot(options, controller, state, payload, metadata = {})
{
  const snapshot = await options.loadSnapshot(buildActionContext(controller, options, state, payload));

  let cacheWrote = false;
  if (typeof options.writeCache === 'function')
  {
    cacheWrote = options.writeCache(snapshot) === true;
  }

  return patchStateWithSnapshot(options, state, snapshot, {
    cacheHydrated: state.cache?.hydrated ?? false,
    cacheSource: metadata.cacheSource ?? 'live',
    cacheWrote,
    snapshotStatus: 'ready',
  });
}

function updateDraft(state, payload)
{
  if (state.draft == null)
  {
    return state;
  }

  const nextDraft = typeof payload === 'function'
    ? payload(cloneValue(state.draft))
    : { ...state.draft, ...(payload && typeof payload === 'object' ? payload : {}) };

  return {
    ...state,
    draft: nextDraft,
    notice: '',
    error: '',
  };
}

export function createManagementWorkflowController(options)
{
  validateOptions(options);

  const controllerId = `workflow-${++workflowControllerSequence}`;
  const invalidationChannel = options.invalidationChannel ?? defaultManagementInvalidationChannel;
  let controller = null;

  const actions = {
    hydrateFromCache(state)
    {
      if (typeof options.readCache !== 'function')
      {
        return {
          ...state,
          cache: {
            ...state.cache,
            hydrated: true,
            source: 'none',
          },
        };
      }

      const cachedSnapshot = options.readCache();
      if (!cachedSnapshot)
      {
        return {
          ...state,
          cache: {
            ...state.cache,
            hydrated: true,
            source: 'miss',
          },
        };
      }

      return patchStateWithSnapshot(options, state, cachedSnapshot, {
        cacheHydrated: true,
        cacheSource: 'cache',
        cacheWrote: false,
      });
    },

    async loadSnapshot(state, payload)
    {
      const nextState = {
        ...state,
        snapshotStatus: 'loading',
        error: '',
      };

      try
      {
        return await loadLiveSnapshot(options, controller, nextState, payload, {
          cacheSource: payload?.reason === 'invalidation' ? 'invalidation' : 'live',
        });
      }
      catch (error)
      {
        return {
          ...state,
          snapshotStatus: 'error',
          error: formatErrorMessage(error, 'Unable to load management snapshot.'),
        };
      }
    },

    startCreate(state, payload)
    {
      return {
        ...state,
        mode: 'create',
        selectionKey: '',
        draft: deriveCreateDraft(options, state.snapshot, state, payload),
        notice: '',
        error: '',
      };
    },

    selectEntry(state, payload)
    {
      const selectionKey = normalizeKey(payload?.selectionKey ?? payload);
      const entry = findEntryByKey(options, state.snapshot, selectionKey);
      if (!entry)
      {
        return state;
      }

      return {
        ...state,
        mode: deriveSelectionMode(options, entry, state.snapshot, state),
        selectionKey,
        draft: deriveSelectionDraft(options, entry, state.snapshot, state, payload),
        notice: '',
        error: '',
      };
    },

    replaceDraft(state, payload)
    {
      return {
        ...state,
        draft: payload == null ? null : cloneValue(payload),
        notice: '',
        error: '',
      };
    },

    patchDraft(state, payload)
    {
      return updateDraft(state, payload);
    },

    resetDraft(state, payload)
    {
      if (state.mode === 'create')
      {
        return {
          ...state,
          draft: deriveCreateDraft(options, state.snapshot, state, payload),
          notice: '',
          error: '',
        };
      }

      const selectedEntry = findEntryByKey(options, state.snapshot, state.selectionKey);
      if (!selectedEntry)
      {
        return {
          ...state,
          mode: 'empty',
          selectionKey: '',
          draft: null,
          notice: '',
          error: '',
        };
      }

      return {
        ...state,
        draft: deriveSelectionDraft(options, selectedEntry, state.snapshot, state, payload),
        notice: '',
        error: '',
      };
    },

    async saveDraft(state, payload)
    {
      if (typeof options.saveRecord !== 'function' || state.draft == null)
      {
        return state;
      }

      try
      {
        const saveResult = await options.saveRecord(buildActionContext(controller, options, state, payload));
        const selectionKey = normalizeKey(
          typeof options.resolveSelectionKeyAfterSave === 'function'
            ? options.resolveSelectionKeyAfterSave({ saveResult, state, payload })
            : saveResult?.selectionKey ?? state.selectionKey
        );

        const refreshedState = await loadLiveSnapshot(options, controller, {
          ...state,
          mutation: {
            ...state.mutation,
            saveStatus: 'saving',
          },
          selectionKey,
          mode: selectionKey ? 'edit' : 'create',
        }, payload);

        const invalidations = Array.isArray(saveResult?.invalidations) ? saveResult.invalidations : [];
        for (const invalidation of invalidations)
        {
          publishManagementInvalidation(invalidationChannel, {
            ...invalidation,
            sourceId: controllerId,
          });
        }

        return {
          ...refreshedState,
          mutation: {
            ...refreshedState.mutation,
            saveStatus: 'saved',
          },
          notice: normalizeKey(saveResult?.notice) || 'Saved.',
          error: '',
        };
      }
      catch (error)
      {
        return {
          ...state,
          mutation: {
            ...state.mutation,
            saveStatus: 'error',
          },
          error: formatErrorMessage(error, 'Unable to save the current record.'),
        };
      }
    },

    async deleteSelection(state, payload)
    {
      if (typeof options.deleteRecord !== 'function')
      {
        return state;
      }

      const selectedEntry = findEntryByKey(options, state.snapshot, state.selectionKey);
      if (!selectedEntry)
      {
        return state;
      }

      try
      {
        const deleteResult = await options.deleteRecord(buildActionContext(controller, options, state, payload));
        const refreshedState = await loadLiveSnapshot(options, controller, {
          ...state,
          mode: 'empty',
          selectionKey: '',
          draft: null,
          mutation: {
            ...state.mutation,
            deleteStatus: 'deleting',
          },
        }, payload);

        const invalidations = Array.isArray(deleteResult?.invalidations) ? deleteResult.invalidations : [];
        for (const invalidation of invalidations)
        {
          publishManagementInvalidation(invalidationChannel, {
            ...invalidation,
            sourceId: controllerId,
          });
        }

        return {
          ...refreshedState,
          mode: refreshedState.mode === 'create' ? 'empty' : refreshedState.mode,
          selectionKey: '',
          draft: null,
          mutation: {
            ...refreshedState.mutation,
            deleteStatus: 'deleted',
          },
          notice: normalizeKey(deleteResult?.notice) || 'Deleted.',
          error: '',
        };
      }
      catch (error)
      {
        return {
          ...state,
          mutation: {
            ...state.mutation,
            deleteStatus: 'error',
          },
          error: formatErrorMessage(error, 'Unable to delete the selected record.'),
        };
      }
    },

    clearBanner(state)
    {
      return {
        ...state,
        notice: '',
        error: '',
      };
    },

    async handleInvalidation(state, payload)
    {
      const invalidation = payload?.invalidation ?? null;
      const nextState = {
        ...state,
        invalidation: {
          count: Number(state.invalidation?.count ?? 0) + 1,
          last: invalidation,
        },
      };

      if (typeof options.shouldRefreshOnInvalidation === 'function'
        && !options.shouldRefreshOnInvalidation({ invalidation, state: nextState }))
      {
        return nextState;
      }

      try
      {
        return await loadLiveSnapshot(options, controller, nextState, {
          reason: 'invalidation',
          invalidation,
        }, {
          cacheSource: 'invalidation',
        });
      }
      catch (error)
      {
        return {
          ...nextState,
          snapshotStatus: 'error',
          error: formatErrorMessage(error, 'Unable to refresh after invalidation.'),
        };
      }
    },
  };

  const store = new StateManager(createInitialWorkflowState(options.initialState), actions);
  let unsubscribe = () => {};

  controller = {
    id: controllerId,
    store,
    dispatch(actionKey, payload)
    {
      return store.dispatch(actionKey, payload);
    },
    destroy()
    {
      unsubscribe();
    },
    get state()
    {
      return store.state;
    },
  };

  unsubscribe = subscribeToManagementInvalidation(
    invalidationChannel,
    {
      ...(options.invalidationFilter || {}),
      ignoredSourceIds: [controllerId],
    },
    (event) => {
      Promise.resolve(controller.dispatch('handleInvalidation', { invalidation: event.invalidation })).catch(() => undefined);
    }
  );

  return controller;
}