import type {
	EffectCatalogResponse,
	GeneratedApiClient,
	HardwareSnapshotResponse,
	MutationEnvelope,
	OutputCapabilitiesResponse,
	OutputDefinition,
	PaletteCatalogResponse,
	PresetKeysResponse,
	PresetMutationResponse,
	PresetValueResponse,
	SegmentDefinition,
	SegmentStatesResponse,
	SegmentsOverviewResponse,
	OutputsResponse,
	UpsertRenderingSegmentStateRequest,
} from '@shell/api/generated-client';

import { StorageCache } from '@shell/storageCache';

/**
 * Centralized frontend data seam for management pages.
 *
 * This layer owns two concerns only:
 * - raw transport calls against the generated browser API client
 * - browser cache registration, read/write, and read-through refresh
 *
 * It does not own page-specific snapshot assembly, view-model derivation,
 * draft creation, or workflow rules.
 */

const DefaultOutputCapabilitiesCacheTtlMs = 12 * 60 * 60 * 1000;
const DefaultPaletteManagementCacheTtlMs = 24 * 60 * 60 * 1000;
const DefaultSceneManagementCacheTtlMs = 24 * 60 * 60 * 1000;
const StaticFrontendSnapshotCacheTtlMs = 100 * 365 * 24 * 60 * 60 * 1000;

/**
 * Browser-authored management snapshots still live outside the generated transport surface.
 */
export interface FrontendPaletteRecord
{
	id: string;
	displayName: string;
	stops: FrontendPaletteStop[];
}

export interface FrontendPaletteStop
{
	index: number;
	color: string; // hex RGBW16
}

export function serializeFrontendPaletteStopsForBackend(stops: FrontendPaletteStop[]): string
{
	return stops.map((stop) => {
		const index = Number.isFinite(stop?.index) ? Math.trunc(stop.index) : 0;
		const color = String(stop?.color ?? '').trim().replace(/^#/, '').toUpperCase();
		return `${index},${color}`;
	}).join('|');
}

export function serializeFrontendPaletteRecordForBackend(record: FrontendPaletteRecord)
{
	return {
		id: record.id,
		displayName: record.displayName,
		stops: serializeFrontendPaletteStopsForBackend(record.stops),
	};
}

export interface FrontendPaletteCuration
{
	schemaVersion: number;
	curatedSavedPaletteIds: string[];
	curatedBuiltInPaletteIds: string[];
}

export interface PaletteManagementSnapshot
{
	savedPalettes: FrontendPaletteRecord[];
	curation: FrontendPaletteCuration;
}

export interface FrontendSceneRecord
{
	id: string;
	displayName: string;
	spec: {
		abstractParameters: unknown[];
		stages: unknown[];
	};
}

export interface FrontendSceneCuration
{
	schemaVersion: number;
	curatedSceneIds: string[];
}

export interface SceneManagementSnapshot
{
	savedScenes: FrontendSceneRecord[];
	curation: FrontendSceneCuration;
}

type FrontendTransportApi = Pick<
	GeneratedApiClient,
	| 'getSystemHardware'
	| 'getEffectCatalog'
	| 'getPaletteCatalog'
	| 'getPresetKeys'
	| 'getPresetValue'
	| 'setPresetValue'
	| 'removePresetValue'
	| 'getRenderingOutputs'
	| 'getRenderingOutputCapabilities'
	| 'addRenderingOutput'
	| 'removeRenderingOutput'
	| 'getRenderingSegmentsOverview'
	| 'getRenderingSegmentStates'
	| 'addRenderingSegmentDefinition'
	| 'removeRenderingSegmentDefinition'
	| 'upsertRenderingSegmentState'
	| 'removeRenderingSegmentState'
	| 'applyRenderingDraft'
	| 'discardRenderingDraft'
>;

interface FrontendDataApiOptions
{
	storage?: Storage | null;
	getCurrentTime?: () => number;
}

interface RenderingOutputCapabilitiesOptions
{
	useCache?: boolean;
	force?: boolean;
}

interface RenderingOutputsOptions
{
	useStorage?: boolean;
	force?: boolean;
}

function defaultNow()
{
	return Date.now();
}

export class FrontendDataApi
{
	private rawApi: FrontendTransportApi;
	private storage: Storage | null;
	private getCurrentTime: () => number;
	private cachedSystemHardware: HardwareSnapshotResponse | null;
	private cachedEffectCatalog: EffectCatalogResponse | null;
	private cachedPaletteCatalog: PaletteCatalogResponse | null;
	private systemHardwareStorage: StorageCache<HardwareSnapshotResponse>;
	private effectCatalogStorage: StorageCache<EffectCatalogResponse>;
	private paletteCatalogStorage: StorageCache<PaletteCatalogResponse>;
	private renderingOutputsStorage: StorageCache<OutputsResponse>;
	private outputCapabilitiesStorage: StorageCache<OutputCapabilitiesResponse>;
	private paletteManagementStorage: StorageCache<PaletteManagementSnapshot>;
	private sceneManagementStorage: StorageCache<SceneManagementSnapshot>;

	constructor(rawApi: FrontendTransportApi, options: FrontendDataApiOptions = {})
	{
		this.rawApi = rawApi;
		this.storage = options.storage ?? globalThis.localStorage;
		this.getCurrentTime = options.getCurrentTime ?? defaultNow;
		this.cachedSystemHardware = null;
		this.cachedEffectCatalog = null;
		this.cachedPaletteCatalog = null;

		this.systemHardwareStorage = new StorageCache<HardwareSnapshotResponse>(this.storage, 'picoled:static:system-hardware', {
			ttlMs: StaticFrontendSnapshotCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});

		this.effectCatalogStorage = new StorageCache<EffectCatalogResponse>(this.storage, 'picoled:static:effect-catalog', {
			ttlMs: StaticFrontendSnapshotCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});

		this.paletteCatalogStorage = new StorageCache<PaletteCatalogResponse>(this.storage, 'picoled:static:palette-catalog', {
			ttlMs: StaticFrontendSnapshotCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});

		this.renderingOutputsStorage = new StorageCache<OutputsResponse>(this.storage, 'picoled:settings:outputs', {
			ttlMs: DefaultOutputCapabilitiesCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});

		this.outputCapabilitiesStorage = new StorageCache<OutputCapabilitiesResponse>(this.storage, 'picoled:settings:outputs', {
			ttlMs: DefaultOutputCapabilitiesCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});

		this.paletteManagementStorage = new StorageCache<PaletteManagementSnapshot>(this.storage, 'picoled:settings:palettes', {
			ttlMs: DefaultPaletteManagementCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});

		this.sceneManagementStorage = new StorageCache<SceneManagementSnapshot>(this.storage, 'picoled:settings:scenes', {
			ttlMs: DefaultSceneManagementCacheTtlMs,
			getCurrentTime: this.getCurrentTime,
		});
	}

	private readStoredSystemHardware()
	{
		return this.systemHardwareStorage.get('snapshot:v1');
	}

	private writeStoredSystemHardware(snapshot: HardwareSnapshotResponse)
	{
		this.cachedSystemHardware = snapshot;
		return this.systemHardwareStorage.set('snapshot:v1', snapshot);
	}

	private readStoredEffectCatalog()
	{
		return this.effectCatalogStorage.get('snapshot:v1');
	}

	private writeStoredEffectCatalog(snapshot: EffectCatalogResponse)
	{
		this.cachedEffectCatalog = snapshot;
		return this.effectCatalogStorage.set('snapshot:v1', snapshot);
	}

	private readStoredPaletteCatalog()
	{
		return this.paletteCatalogStorage.get('snapshot:v1');
	}

	private writeStoredPaletteCatalog(snapshot: PaletteCatalogResponse)
	{
		this.cachedPaletteCatalog = snapshot;
		return this.paletteCatalogStorage.set('snapshot:v1', snapshot);
	}

	private readStoredRenderingOutputs()
	{
		return this.renderingOutputsStorage.get('outputs:v1');
	}

	private writeStoredRenderingOutputs(snapshot: OutputsResponse)
	{
		return this.renderingOutputsStorage.set('outputs:v1', snapshot);
	}

	private deleteStoredRenderingOutputs()
	{
		return this.renderingOutputsStorage.delete('outputs:v1');
	}

	private clearStoredRenderingOutputs()
	{
		return this.renderingOutputsStorage.clear();
	}

	private readStoredOutputCapabilities()
	{
		return this.outputCapabilitiesStorage.get('capabilities:v1');
	}

	private writeStoredOutputCapabilities(snapshot: OutputCapabilitiesResponse)
	{
		return this.outputCapabilitiesStorage.set('capabilities:v1', snapshot);
	}

	private deleteStoredOutputCapabilities()
	{
		return this.outputCapabilitiesStorage.delete('capabilities:v1');
	}

	private clearStoredOutputCapabilities()
	{
		return this.outputCapabilitiesStorage.clear();
	}

	private readStoredPaletteManagement()
	{
		return this.paletteManagementStorage.get('snapshot:v1');
	}

	private writeStoredPaletteManagement(snapshot: PaletteManagementSnapshot)
	{
		return this.paletteManagementStorage.set('snapshot:v1', snapshot);
	}

	private deleteStoredPaletteManagement()
	{
		return this.paletteManagementStorage.delete('snapshot:v1');
	}

	private clearStoredPaletteManagement()
	{
		return this.paletteManagementStorage.clear();
	}

	private readStoredSceneManagement()
	{
		return this.sceneManagementStorage.get('snapshot:v1');
	}

	private writeStoredSceneManagement(snapshot: SceneManagementSnapshot)
	{
		return this.sceneManagementStorage.set('snapshot:v1', snapshot);
	}

	private deleteStoredSceneManagement()
	{
		return this.sceneManagementStorage.delete('snapshot:v1');
	}

	private clearStoredSceneManagement()
	{
		return this.sceneManagementStorage.clear();
	}

	private async refreshStoredRenderingOutputs(): Promise<OutputsResponse>
	{
		const snapshot = await this.rawApi.getRenderingOutputs();
		this.writeStoredRenderingOutputs(snapshot);
		return snapshot;
	}

	async getSystemHardware(): Promise<HardwareSnapshotResponse>
	{
		if (this.cachedSystemHardware)
		{
			return this.cachedSystemHardware;
		}

		const storedSnapshot = this.readStoredSystemHardware();
		if (storedSnapshot)
		{
			this.cachedSystemHardware = storedSnapshot;
			return storedSnapshot;
		}

		const liveSnapshot = await this.rawApi.getSystemHardware();
		this.writeStoredSystemHardware(liveSnapshot);
		return liveSnapshot;
	}

	async getEffectCatalog(): Promise<EffectCatalogResponse>
	{
		if (this.cachedEffectCatalog)
		{
			return this.cachedEffectCatalog;
		}

		const storedSnapshot = this.readStoredEffectCatalog();
		if (storedSnapshot)
		{
			this.cachedEffectCatalog = storedSnapshot;
			return storedSnapshot;
		}

		const liveSnapshot = await this.rawApi.getEffectCatalog();
		this.writeStoredEffectCatalog(liveSnapshot);
		return liveSnapshot;
	}

	async getPaletteCatalog(): Promise<PaletteCatalogResponse>
	{
		if (this.cachedPaletteCatalog)
		{
			return this.cachedPaletteCatalog;
		}

		const storedSnapshot = this.readStoredPaletteCatalog();
		if (storedSnapshot)
		{
			this.cachedPaletteCatalog = storedSnapshot;
			return storedSnapshot;
		}

		const liveSnapshot = await this.rawApi.getPaletteCatalog();
		this.writeStoredPaletteCatalog(liveSnapshot);
		return liveSnapshot;
	}

	async getPresetKeys(startsWith: string | undefined): Promise<PresetKeysResponse>
	{
		return await this.rawApi.getPresetKeys({ startsWith });
	}

	async getPresetValue(presetKey: string): Promise<PresetValueResponse>
	{
		return await this.rawApi.getPresetValue({ presetKey });
	}

	async setPresetValue(key: string, value: unknown): Promise<PresetMutationResponse>
	{
		return await this.rawApi.setPresetValue({ key, value });
	}

	async removePresetValue(key: string): Promise<PresetMutationResponse>
	{
		return await this.rawApi.removePresetValue({ key });
	}

	async getRenderingOutputs(options: RenderingOutputsOptions = {}): Promise<OutputsResponse>
	{
		if (options.useStorage !== false && options.force !== true)
		{
			const storedSnapshot = this.readStoredRenderingOutputs();
			if (storedSnapshot)
			{
				return storedSnapshot;
			}
		}

		return await this.refreshStoredRenderingOutputs();
	}

	async getRenderingOutputCapabilities(options: RenderingOutputCapabilitiesOptions = {}): Promise<OutputCapabilitiesResponse>
	{
		if (options.useCache === false)
		{
			return await this.rawApi.getRenderingOutputCapabilities();
		}

		if (options.force !== true)
		{
			const cachedSnapshot = this.readStoredOutputCapabilities();
			if (cachedSnapshot)
			{
				return cachedSnapshot;
			}
		}

		const liveSnapshot = await this.rawApi.getRenderingOutputCapabilities();
		this.writeStoredOutputCapabilities(liveSnapshot);
		return liveSnapshot;
	}

	async addRenderingOutput(output: OutputDefinition): Promise<MutationEnvelope>
	{
		const response = await this.rawApi.addRenderingOutput({ output });

		try
		{
			await this.refreshStoredRenderingOutputs();
		}
		catch
		{
			this.deleteStoredRenderingOutputs();
		}

		return response;
	}

	async removeRenderingOutput(outputKey: string): Promise<MutationEnvelope>
	{
		const response = await this.rawApi.removeRenderingOutput({ outputKey });

		try
		{
			await this.refreshStoredRenderingOutputs();
		}
		catch
		{
			this.deleteStoredRenderingOutputs();
		}

		return response;
	}

	async getRenderingSegmentsOverview(): Promise<SegmentsOverviewResponse>
	{
		return await this.rawApi.getRenderingSegmentsOverview();
	}

	async getRenderingSegmentStates(): Promise<SegmentStatesResponse>
	{
		return await this.rawApi.getRenderingSegmentStates();
	}

	async addRenderingSegmentDefinition(segment: SegmentDefinition): Promise<MutationEnvelope>
	{
		return await this.rawApi.addRenderingSegmentDefinition({ segment });
	}

	async removeRenderingSegmentDefinition(segmentKey: string): Promise<MutationEnvelope>
	{
		return await this.rawApi.removeRenderingSegmentDefinition({ segmentKey });
	}

	async upsertRenderingSegmentState(payload: UpsertRenderingSegmentStateRequest): Promise<MutationEnvelope>
	{
		return await this.rawApi.upsertRenderingSegmentState(payload);
	}

	async removeRenderingSegmentState(segmentKey: string): Promise<MutationEnvelope>
	{
		return await this.rawApi.removeRenderingSegmentState({ segmentKey });
	}

	async applyRenderingDraft(): Promise<MutationEnvelope>
	{
		return await this.rawApi.applyRenderingDraft();
	}

	async discardRenderingDraft(): Promise<MutationEnvelope>
	{
		return await this.rawApi.discardRenderingDraft();
	}
}

export function createFrontendDataApi(rawApi: FrontendTransportApi, options: FrontendDataApiOptions = {})
{
	return new FrontendDataApi(rawApi, options);
}