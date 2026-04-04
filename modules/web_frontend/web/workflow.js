import { StateManager } from '../../../web/src/stateManager.js';
import {
	defaultManagementInvalidationChannel,
	publishManagementInvalidation,
	subscribeToManagementInvalidation,
} from '../../../web/src/management/invalidation.js';

/**
 * Shared action keys for workflow-page stores.
 *
 * Pages should dispatch these constants instead of hard-coding action names.
 */
export const WorkflowActionKeys = Object.freeze({
	HYDRATE_FROM_CACHE: 'hydrateFromCache',
	LOAD_SNAPSHOT: 'loadSnapshot',
	START_CREATE: 'startCreate',
	SELECT_ENTRY: 'selectEntry',
	REPLACE_DRAFT: 'replaceDraft',
	PATCH_DRAFT: 'patchDraft',
	RESET_DRAFT: 'resetDraft',
	SAVE_DRAFT: 'saveDraft',
	DELETE_SELECTION: 'deleteSelection',
	CLEAR_BANNER: 'clearBanner',
	HANDLE_INVALIDATION: 'handleInvalidation',
});

/**
 * @typedef {object} WorkflowActionContext
 * @property {WorkflowStore} store
 * The active workflow store instance.
 *
 * @property {object} state
 * The current workflow state value for the action.
 *
 * @property {object|null} draft
 * A cloned draft snapshot, or null when no draft is active.
 *
 * @property {any} payload
 * The payload passed to the current action.
 *
 * @property {object|null} selectedEntry
 * The selected entry resolved from the current snapshot and selection key.
 *
 * @property {string} selectionKey
 * The normalized selection key for the current workflow state.
 *
 * @property {object|null} snapshot
 * The current loaded snapshot.
 */

/**
 * @typedef {object} WorkflowInvalidation
 * @property {string} [scope]
 * @property {string[]} [scopes]
 * @property {string} [reason]
 * @property {string[]} [keys]
 * @property {string} [sourceId]
 */

/**
 * @typedef {object} WorkflowMutationResult
 * @property {string} [selectionKey]
 * Optional key to select after a successful save.
 *
 * @property {string} [notice]
 * Optional success notice to surface in workflow banner state.
 *
 * @property {WorkflowInvalidation[]} [invalidations]
 * Optional typed invalidations to publish after a mutation completes.
 */

/**
 * @typedef {object} WorkflowStoreOptions
 * @property {object} [initialState]
 * Extra page-local state merged onto the shared workflow baseline.
 *
 * @property {(context: WorkflowActionContext) => Promise<object>|object} loadSnapshot
 * Required. Loads the authoritative live snapshot for the page.
 *
 * @property {(snapshot: object|null) => object[]} getEntries
 * Required. Returns the list of selectable entries from a snapshot.
 *
 * @property {(entry: object) => string} [getEntryKey]
 * Returns the stable selection key for an entry. Defaults to `entry.id` or `entry.key`.
 *
 * @property {(args: { entry: object, snapshot: object|null, state: object }) => string} [deriveSelectionMode]
 * Maps a selected entry to a visible mode such as `edit` or `readonly`. Defaults to `edit`.
 *
 * @property {(args: { snapshot: object|null, state: object, payload: any }) => object|null} createDraftForCreate
 * Required. Creates the draft used when the user enters the create flow.
 *
 * @property {(args: { entry: object, snapshot: object|null, state: object, payload: any }) => object|null} createDraftForSelection
 * Required. Creates the draft used when the user selects an existing entry.
 *
 * @property {(args: { draft: object|null, snapshot: object|null, state: object }) => object|null} [rebaseCreateDraft]
 * Rebuilds a create draft when a live snapshot arrives while the store remains in create mode.
 *
 * @property {(args: { snapshot: object|null, state: object, metadata: object }) => object} [deriveStatePatchFromSnapshot]
 * Derives extra page-local state from a reconciled snapshot.
 *
 * @property {() => object|null} [readCache]
 * Reads a browser-local cached snapshot before the first live refresh.
 *
 * @property {(snapshot: object|null) => boolean} [writeCache]
 * Persists a live snapshot into the page cache seam.
 *
 * @property {(context: WorkflowActionContext) => Promise<WorkflowMutationResult>|WorkflowMutationResult} [saveRecord]
 * Persists the current draft.
 *
 * @property {(args: { saveResult: WorkflowMutationResult, state: object, payload: any }) => string} [resolveSelectionKeyAfterSave]
 * Overrides how the store chooses the selected key after save.
 *
 * @property {(context: WorkflowActionContext) => Promise<WorkflowMutationResult>|WorkflowMutationResult} [deleteRecord]
 * Deletes the currently selected record.
 *
 * @property {boolean} [selectFirstEntry]
 * When true, the store selects the first available entry after snapshot reconciliation.
 *
 * @property {EventTarget} [invalidationChannel]
 * Invalidation channel to subscribe to. Defaults to the shared management invalidation channel.
 *
 * @property {object} [invalidationFilter]
 * Filter forwarded to the invalidation subscription.
 *
 * @property {(args: { invalidation: WorkflowInvalidation|null, state: object }) => boolean} [shouldRefreshOnInvalidation]
 * When present, decides whether a matching invalidation should trigger a snapshot refresh.
 */

let workflowStoreSequence = 0;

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

export function createInitialWorkflowState(initialState = {})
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
		throw new TypeError('WorkflowStore requires loadSnapshot().');
	}

	if (typeof options?.getEntries !== 'function')
	{
		throw new TypeError('WorkflowStore requires getEntries().');
	}

	if (typeof options?.createDraftForCreate !== 'function')
	{
		throw new TypeError('WorkflowStore requires createDraftForCreate().');
	}

	if (typeof options?.createDraftForSelection !== 'function')
	{
		throw new TypeError('WorkflowStore requires createDraftForSelection().');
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

export class WorkflowStore extends StateManager
{
	/**
	 * Creates a reusable base store for Settings-style workflow pages.
	 *
	 * @param {WorkflowStoreOptions} options
	 */
	constructor(options)
	{
		validateOptions(options);

		const storeId = `workflow-${++workflowStoreSequence}`;
		const invalidationChannel = options.invalidationChannel ?? defaultManagementInvalidationChannel;
		let store = null;

		const buildActionContext = (state, payload) => {
			const selectedEntry = findEntryByKey(options, state.snapshot, state.selectionKey);
			return {
				store,
				state,
				draft: state.draft == null ? null : cloneValue(state.draft),
				payload,
				selectedEntry,
				selectionKey: state.selectionKey,
				snapshot: state.snapshot,
			};
		};

		const loadLiveSnapshot = async (state, payload, metadata = {}) => {
			const snapshot = await options.loadSnapshot(buildActionContext(state, payload));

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
		};

		const actions = {
			[WorkflowActionKeys.HYDRATE_FROM_CACHE](state)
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

			async [WorkflowActionKeys.LOAD_SNAPSHOT](state, payload)
			{
				const nextState = {
					...state,
					snapshotStatus: 'loading',
					error: '',
				};

				try
				{
					return await loadLiveSnapshot(nextState, payload, {
						cacheSource: payload?.reason === 'invalidation' ? 'invalidation' : 'live',
					});
				}
				catch (error)
				{
					return {
						...state,
						snapshotStatus: 'error',
						error: formatErrorMessage(error, 'Unable to load workflow snapshot.'),
					};
				}
			},

			[WorkflowActionKeys.START_CREATE](state, payload)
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

			[WorkflowActionKeys.SELECT_ENTRY](state, payload)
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

			[WorkflowActionKeys.REPLACE_DRAFT](state, payload)
			{
				return {
					...state,
					draft: payload == null ? null : cloneValue(payload),
					notice: '',
					error: '',
				};
			},

			[WorkflowActionKeys.PATCH_DRAFT](state, payload)
			{
				return updateDraft(state, payload);
			},

			[WorkflowActionKeys.RESET_DRAFT](state, payload)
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

			async [WorkflowActionKeys.SAVE_DRAFT](state, payload)
			{
				if (typeof options.saveRecord !== 'function' || state.draft == null)
				{
					return state;
				}

				try
				{
					const saveResult = await options.saveRecord(buildActionContext(state, payload));
					const selectionKey = normalizeKey(
						typeof options.resolveSelectionKeyAfterSave === 'function'
							? options.resolveSelectionKeyAfterSave({ saveResult, state, payload })
							: saveResult?.selectionKey ?? state.selectionKey
					);

					const refreshedState = await loadLiveSnapshot({
						...state,
						mutation: {
							...state.mutation,
							saveStatus: 'saving',
						},
						selectionKey,
						mode: selectionKey ? 'edit' : 'create',
					}, payload);

					const invalidations = Array.isArray(saveResult?.invalidations) ? saveResult.invalidations : [];
					invalidations.forEach((invalidation) => {
						publishManagementInvalidation(invalidationChannel, {
							...invalidation,
							sourceId: storeId,
						});
					});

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

			async [WorkflowActionKeys.DELETE_SELECTION](state, payload)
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
					const deleteResult = await options.deleteRecord(buildActionContext(state, payload));
					const refreshedState = await loadLiveSnapshot({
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
					invalidations.forEach((invalidation) => {
						publishManagementInvalidation(invalidationChannel, {
							...invalidation,
							sourceId: storeId,
						});
					});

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

			[WorkflowActionKeys.CLEAR_BANNER](state)
			{
				return {
					...state,
					notice: '',
					error: '',
				};
			},

			async [WorkflowActionKeys.HANDLE_INVALIDATION](state, payload)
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
					return await loadLiveSnapshot(nextState, {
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

		super(createInitialWorkflowState(options.initialState), actions);

		this.id = storeId;
		this.options = options;
		this.unsubscribe = subscribeToManagementInvalidation(
			invalidationChannel,
			{
				...(options.invalidationFilter || {}),
				ignoredSourceIds: [storeId],
			},
			(event) => {
				Promise.resolve(this.dispatch(WorkflowActionKeys.HANDLE_INVALIDATION, {
					invalidation: event.invalidation,
				})).catch(() => undefined);
			}
		);

		store = this;
	}

	destroy()
	{
		this.unsubscribe();
	}
}

export function createWorkflowStore(options)
{
	return new WorkflowStore(options);
}
