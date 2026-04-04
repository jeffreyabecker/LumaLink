import { StateManager } from '../../../web/src/stateManager';
import {
	defaultManagementInvalidationChannel,
	publishManagementInvalidation,
	subscribeToManagementInvalidation,
} from '../../../web/src/management/invalidation';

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
}) as const;

export interface WorkflowInvalidation
{
	scope?: string;
	scopes?: string[];
	reason?: string;
	keys?: string[];
	sourceId?: string;
	metadata?: Record<string, unknown>;
}

export interface WorkflowMutationResult
{
	selectionKey?: string;
	notice?: string;
	invalidations?: WorkflowInvalidation[];
}

export interface WorkflowCacheState
{
	hydrated: boolean;
	source: string;
	wrote: boolean;
}

export interface WorkflowInvalidationState
{
	count: number;
	last: WorkflowInvalidation | null;
}

export interface WorkflowMutationState
{
	saveStatus: string;
	deleteStatus: string;
}

export type WorkflowState<TSnapshot, TDraft, TExtraState extends object = Record<string, never>> = TExtraState & {
	mode: string;
	selectionKey: string;
	draft: TDraft | null;
	snapshot: TSnapshot | null;
	snapshotStatus: 'idle' | 'loading' | 'ready' | 'error';
	notice: string;
	error: string;
	cache: WorkflowCacheState;
	invalidation: WorkflowInvalidationState;
	mutation: WorkflowMutationState;
};

export interface WorkflowPatchMetadata
{
	snapshotStatus?: 'idle' | 'loading' | 'ready' | 'error';
	clearError?: boolean;
	cacheHydrated?: boolean;
	cacheSource?: string;
	cacheWrote?: boolean;
}

export interface WorkflowActionContext<
	TSnapshot,
	TDraft,
	TEntry,
	TExtraState extends object = Record<string, never>,
	TPayload = unknown,
>
{
	store: WorkflowStore<TSnapshot, TDraft, TEntry, TExtraState> | null;
	state: WorkflowState<TSnapshot, TDraft, TExtraState>;
	draft: TDraft | null;
	payload: TPayload;
	selectedEntry: TEntry | null;
	selectionKey: string;
	snapshot: TSnapshot | null;
}

export interface WorkflowStoreOptions<
	TSnapshot,
	TDraft,
	TEntry,
	TExtraState extends object = Record<string, never>,
	TPayload = unknown,
	TMutationResult extends WorkflowMutationResult = WorkflowMutationResult,
>
{
	initialState?: TExtraState;
	loadSnapshot: (context: WorkflowActionContext<TSnapshot, TDraft, TEntry, TExtraState, TPayload>) => Promise<TSnapshot | null> | TSnapshot | null;
	getEntries: (snapshot: TSnapshot | null) => TEntry[];
	getEntryKey?: (entry: TEntry) => string;
	deriveSelectionMode?: (args: { entry: TEntry; snapshot: TSnapshot | null; state: WorkflowState<TSnapshot, TDraft, TExtraState> }) => string;
	createDraftForCreate: (args: { snapshot: TSnapshot | null; state: WorkflowState<TSnapshot, TDraft, TExtraState>; payload: TPayload }) => TDraft | null;
	createDraftForSelection: (args: { entry: TEntry; snapshot: TSnapshot | null; state: WorkflowState<TSnapshot, TDraft, TExtraState>; payload: TPayload }) => TDraft | null;
	rebaseCreateDraft?: (args: { draft: TDraft | null; snapshot: TSnapshot | null; state: WorkflowState<TSnapshot, TDraft, TExtraState> }) => TDraft | null;
	deriveStatePatchFromSnapshot?: (args: {
		snapshot: TSnapshot | null;
		state: WorkflowState<TSnapshot, TDraft, TExtraState>;
		metadata: WorkflowPatchMetadata;
	}) => Partial<TExtraState>;
	readCache?: () => TSnapshot | null;
	writeCache?: (snapshot: TSnapshot | null) => boolean;
	saveRecord?: (context: WorkflowActionContext<TSnapshot, TDraft, TEntry, TExtraState, TPayload>) => Promise<TMutationResult> | TMutationResult;
	resolveSelectionKeyAfterSave?: (args: {
		saveResult: TMutationResult;
		state: WorkflowState<TSnapshot, TDraft, TExtraState>;
		payload: TPayload;
	}) => string;
	deleteRecord?: (context: WorkflowActionContext<TSnapshot, TDraft, TEntry, TExtraState, TPayload>) => Promise<TMutationResult> | TMutationResult;
	selectFirstEntry?: boolean;
	invalidationChannel?: EventTarget;
	invalidationFilter?: Record<string, unknown>;
	shouldRefreshOnInvalidation?: (args: {
		invalidation: WorkflowInvalidation | null;
		state: WorkflowState<TSnapshot, TDraft, TExtraState>;
	}) => boolean;
}

let workflowStoreSequence = 0;

function cloneValue<TValue>(value: TValue): TValue
{
	if (typeof globalThis.structuredClone === 'function')
	{
		return globalThis.structuredClone(value);
	}

	return JSON.parse(JSON.stringify(value));
}

function normalizeKey(value: unknown): string
{
	return String(value || '').trim();
}

function formatErrorMessage(error: unknown, fallback: string): string
{
	if (error instanceof Error && typeof error.message === 'string' && error.message.trim().length > 0)
	{
		return error.message.trim();
	}

	return fallback;
}

export function createInitialWorkflowState<TSnapshot, TDraft, TExtraState extends object = Record<string, never>>(
	initialState: TExtraState = {} as TExtraState,
): WorkflowState<TSnapshot, TDraft, TExtraState>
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
	} as WorkflowState<TSnapshot, TDraft, TExtraState>;
}

function validateOptions<TSnapshot, TDraft, TEntry, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
): void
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

function getEntries<TSnapshot, TDraft, TEntry, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	snapshot: TSnapshot | null,
): TEntry[]
{
	const entries = options.getEntries(snapshot);
	return Array.isArray(entries) ? entries : [];
}

function getEntryKey<TSnapshot, TDraft, TEntry extends { id?: string; key?: string }, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	entry: TEntry,
): string
{
	if (typeof options.getEntryKey === 'function')
	{
		return normalizeKey(options.getEntryKey(entry));
	}

	return normalizeKey(entry?.id ?? entry?.key);
}

function findEntryByKey<TSnapshot, TDraft, TEntry extends { id?: string; key?: string }, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	snapshot: TSnapshot | null,
	selectionKey: string,
): TEntry | null
{
	const key = normalizeKey(selectionKey);
	if (!key)
	{
		return null;
	}

	return getEntries(options, snapshot).find((entry) => getEntryKey(options, entry) === key) ?? null;
}

function deriveSelectionMode<TSnapshot, TDraft, TEntry extends { id?: string; key?: string }, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	entry: TEntry,
	snapshot: TSnapshot | null,
	state: WorkflowState<TSnapshot, TDraft, TExtraState>,
): string
{
	if (typeof options.deriveSelectionMode === 'function')
	{
		return normalizeKey(options.deriveSelectionMode({ entry, snapshot, state })) || 'edit';
	}

	return 'edit';
}

function deriveCreateDraft<TSnapshot, TDraft, TEntry, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	snapshot: TSnapshot | null,
	state: WorkflowState<TSnapshot, TDraft, TExtraState>,
	payload: TPayload,
): TDraft | null
{
	const draft = options.createDraftForCreate({ snapshot, state, payload });
	return draft == null ? null : cloneValue(draft);
}

function deriveSelectionDraft<TSnapshot, TDraft, TEntry, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	entry: TEntry,
	snapshot: TSnapshot | null,
	state: WorkflowState<TSnapshot, TDraft, TExtraState>,
	payload: TPayload,
): TDraft | null
{
	const draft = options.createDraftForSelection({ entry, snapshot, state, payload });
	return draft == null ? null : cloneValue(draft);
}

function rebaseCreateDraft<TSnapshot, TDraft, TEntry, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	draft: TDraft | null,
	snapshot: TSnapshot | null,
	state: WorkflowState<TSnapshot, TDraft, TExtraState>,
): TDraft | null
{
	if (typeof options.rebaseCreateDraft === 'function')
	{
		const rebasedDraft = options.rebaseCreateDraft({ draft, snapshot, state });
		return rebasedDraft == null ? null : cloneValue(rebasedDraft);
	}

	return draft == null ? deriveCreateDraft(options, snapshot, state) : cloneValue(draft);
}

function patchStateWithSnapshot<TSnapshot, TDraft, TEntry extends { id?: string; key?: string }, TExtraState extends object, TPayload, TMutationResult extends WorkflowMutationResult>(
	options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>,
	state: WorkflowState<TSnapshot, TDraft, TExtraState>,
	snapshot: TSnapshot | null,
	metadata: WorkflowPatchMetadata = {},
): WorkflowState<TSnapshot, TDraft, TExtraState>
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
	} as WorkflowState<TSnapshot, TDraft, TExtraState>;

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

function updateDraft<TSnapshot, TDraft extends object, TExtraState extends object>(
	state: WorkflowState<TSnapshot, TDraft, TExtraState>,
	payload: Partial<TDraft> | ((draft: TDraft) => TDraft),
): WorkflowState<TSnapshot, TDraft, TExtraState>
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

export class WorkflowStore<
	TSnapshot,
	TDraft extends object,
	TEntry extends { id?: string; key?: string },
	TExtraState extends object = Record<string, never>,
	TPayload = unknown,
	TMutationResult extends WorkflowMutationResult = WorkflowMutationResult,
> extends StateManager<WorkflowState<TSnapshot, TDraft, TExtraState>>
{
	readonly id: string;
	readonly options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>;
	readonly unsubscribe: () => void;

	constructor(options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>)
	{
		validateOptions(options);

		const storeId = `workflow-${++workflowStoreSequence}`;
		const invalidationChannel = options.invalidationChannel ?? defaultManagementInvalidationChannel;
		let store: WorkflowStore<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult> | null = null;

		const buildActionContext = (state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload) => {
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

		const loadLiveSnapshot = async (
			state: WorkflowState<TSnapshot, TDraft, TExtraState>,
			payload: TPayload,
			metadata: WorkflowPatchMetadata = {},
		) => {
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
			[WorkflowActionKeys.HYDRATE_FROM_CACHE](state: WorkflowState<TSnapshot, TDraft, TExtraState>)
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

			async [WorkflowActionKeys.LOAD_SNAPSHOT](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload & { reason?: string })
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

			[WorkflowActionKeys.START_CREATE](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload)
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

			[WorkflowActionKeys.SELECT_ENTRY](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload & { selectionKey?: string } | string)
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

			[WorkflowActionKeys.REPLACE_DRAFT](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TDraft | null)
			{
				return {
					...state,
					draft: payload == null ? null : cloneValue(payload),
					notice: '',
					error: '',
				};
			},

			[WorkflowActionKeys.PATCH_DRAFT](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: Partial<TDraft> | ((draft: TDraft) => TDraft))
			{
				return updateDraft(state, payload);
			},

			[WorkflowActionKeys.RESET_DRAFT](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload)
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

			async [WorkflowActionKeys.SAVE_DRAFT](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload)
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

			async [WorkflowActionKeys.DELETE_SELECTION](state: WorkflowState<TSnapshot, TDraft, TExtraState>, payload: TPayload)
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

			[WorkflowActionKeys.CLEAR_BANNER](state: WorkflowState<TSnapshot, TDraft, TExtraState>)
			{
				return {
					...state,
					notice: '',
					error: '',
				};
			},

			async [WorkflowActionKeys.HANDLE_INVALIDATION](
				state: WorkflowState<TSnapshot, TDraft, TExtraState>,
				payload: { invalidation?: WorkflowInvalidation | null },
			)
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

		super(createInitialWorkflowState<TSnapshot, TDraft, TExtraState>(options.initialState), actions);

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

		destroy(): void
	{
		this.unsubscribe();
	}
}

	export function createWorkflowStore<
		TSnapshot,
		TDraft extends object,
		TEntry extends { id?: string; key?: string },
		TExtraState extends object = Record<string, never>,
		TPayload = unknown,
		TMutationResult extends WorkflowMutationResult = WorkflowMutationResult,
	>(options: WorkflowStoreOptions<TSnapshot, TDraft, TEntry, TExtraState, TPayload, TMutationResult>)
{
	return new WorkflowStore(options);
}
