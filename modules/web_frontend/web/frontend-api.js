import { StorageCache } from '../../../web/src/storageCache.js';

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

export const FrontendDataCacheKeys = Object.freeze({
	OUTPUT_CAPABILITIES: 'outputs.capabilities',
	PALETTE_MANAGEMENT: 'palettes.management',
	SCENE_MANAGEMENT: 'scenes.management',
});

const DefaultOutputCapabilitiesCacheTtlMs = 12 * 60 * 60 * 1000;
const DefaultPaletteManagementCacheTtlMs = 24 * 60 * 60 * 1000;
const DefaultSceneManagementCacheTtlMs = 24 * 60 * 60 * 1000;

function defaultNow()
{
	return Date.now();
}

function validateRawApi(rawApi)
{
	if (!rawApi || typeof rawApi !== 'object')
	{
		throw new TypeError('FrontendDataApi requires a raw API object.');
	}
}

function validateCacheName(name)
{
	const normalized = String(name || '').trim();
if (!normalized)
	{
		throw new TypeError('FrontendDataApi cache name must be a non-empty string.');
	}

	return normalized;
}

function validateCacheConfig(config)
{
	if (!config || typeof config !== 'object')
	{
		throw new TypeError('FrontendDataApi cache config must be an object.');
	}

	if (typeof config.keyPrefix !== 'string' || config.keyPrefix.trim().length === 0)
	{
		throw new TypeError('FrontendDataApi cache config requires keyPrefix.');
	}

	if (typeof config.entryKey !== 'string' || config.entryKey.trim().length === 0)
	{
		throw new TypeError('FrontendDataApi cache config requires entryKey.');
	}
}

function createCacheAdapter(storage, getCurrentTime, config)
{
	validateCacheConfig(config);

	const cache = new StorageCache(storage, config.keyPrefix, {
		ttlMs: config.ttlMs,
		validator: typeof config.validator === 'function' ? config.validator : (() => true),
		getCurrentTime,
	});

	return {
		name: config.name,
		keyPrefix: config.keyPrefix,
		entryKey: config.entryKey,
		ttlMs: config.ttlMs,
		read(storageOverride = storage)
		{
			return cache.get(config.entryKey);
		},
		write(snapshot, storageOverride = storage)
		{
			if (storageOverride !== storage)
			{
				return new StorageCache(storageOverride, config.keyPrefix, {
					ttlMs: config.ttlMs,
					validator: typeof config.validator === 'function' ? config.validator : (() => true),
					getCurrentTime,
				}).set(config.entryKey, snapshot);
			}

			return cache.set(config.entryKey, snapshot);
		},
		delete(storageOverride = storage)
		{
			if (storageOverride !== storage)
			{
				return new StorageCache(storageOverride, config.keyPrefix, {
					ttlMs: config.ttlMs,
					validator: typeof config.validator === 'function' ? config.validator : (() => true),
					getCurrentTime,
				}).delete(config.entryKey);
			}

			return cache.delete(config.entryKey);
		},
		clear(storageOverride = storage)
		{
			if (storageOverride !== storage)
			{
				return new StorageCache(storageOverride, config.keyPrefix, {
					ttlMs: config.ttlMs,
					validator: typeof config.validator === 'function' ? config.validator : (() => true),
					getCurrentTime,
				}).clear();
			}

			return cache.clear();
		},
	};
}

function isValidOutputCapabilitiesSnapshot(snapshot)
{
	return Boolean(snapshot)
		&& typeof snapshot === 'object'
		&& Array.isArray(snapshot.capabilities)
		&& Number.isInteger(snapshot.schemaVersion)
		&& Number.isInteger(snapshot.capabilityVersion);
}

function isValidPaletteRecord(record)
{
	return Boolean(record)
		&& typeof record === 'object'
		&& typeof record.id === 'string'
		&& record.id.length > 0
		&& typeof record.displayName === 'string'
		&& record.displayName.length > 0
		&& typeof record.stops === 'string'
		&& record.stops.length > 0;
}

function isValidPaletteCuration(curation)
{
	return Boolean(curation)
		&& typeof curation === 'object'
		&& Number.isInteger(curation.schemaVersion)
		&& Array.isArray(curation.curatedSavedPaletteIds)
		&& Array.isArray(curation.curatedBuiltInPaletteIds);
}

function isValidPaletteManagementSnapshot(snapshot)
{
	return Boolean(snapshot)
		&& typeof snapshot === 'object'
		&& Array.isArray(snapshot.savedPalettes)
		&& snapshot.savedPalettes.every(isValidPaletteRecord)
		&& isValidPaletteCuration(snapshot.curation);
}

function isValidSceneRecord(record)
{
	return Boolean(record)
		&& typeof record === 'object'
		&& typeof record.id === 'string'
		&& record.id.length > 0
		&& typeof record.displayName === 'string'
		&& record.displayName.length > 0
		&& typeof record.spec === 'object'
		&& record.spec !== null
		&& Array.isArray(record.spec.abstractParameters)
		&& Array.isArray(record.spec.stages);
}

function isValidSceneCuration(curation)
{
	return Boolean(curation)
		&& typeof curation === 'object'
		&& Number.isInteger(curation.schemaVersion)
		&& Array.isArray(curation.curatedSceneIds);
}

function isValidSceneManagementSnapshot(snapshot)
{
	return Boolean(snapshot)
		&& typeof snapshot === 'object'
		&& Array.isArray(snapshot.savedScenes)
		&& snapshot.savedScenes.every(isValidSceneRecord)
		&& isValidSceneCuration(snapshot.curation);
}

export function createDefaultFrontendDataCacheDefinitions()
{
	return [
		{
			name: FrontendDataCacheKeys.OUTPUT_CAPABILITIES,
			keyPrefix: 'picoled:settings:outputs',
			entryKey: 'capabilities:v1',
			ttlMs: DefaultOutputCapabilitiesCacheTtlMs,
			validator: isValidOutputCapabilitiesSnapshot,
		},
		{
			name: FrontendDataCacheKeys.PALETTE_MANAGEMENT,
			keyPrefix: 'picoled:settings:palettes',
			entryKey: 'snapshot:v1',
			ttlMs: DefaultPaletteManagementCacheTtlMs,
			validator: isValidPaletteManagementSnapshot,
		},
		{
			name: FrontendDataCacheKeys.SCENE_MANAGEMENT,
			keyPrefix: 'picoled:settings:scenes',
			entryKey: 'snapshot:v1',
			ttlMs: DefaultSceneManagementCacheTtlMs,
			validator: isValidSceneManagementSnapshot,
		},
	];
}

export class FrontendDataApi
{
	constructor(rawApi, options = {})
	{
		validateRawApi(rawApi);

		this.rawApi = rawApi;
		this.storage = options.storage ?? globalThis.localStorage;
		this.getCurrentTime = typeof options.getCurrentTime === 'function' ? options.getCurrentTime : defaultNow;
		this.caches = new Map();

		const cacheDefinitions = Array.isArray(options.cacheDefinitions)
			? options.cacheDefinitions
			: createDefaultFrontendDataCacheDefinitions();

		cacheDefinitions.forEach((definition) => {
			this.registerCache(definition.name, definition);
		});
	}

	registerCache(name, config)
	{
		const normalizedName = validateCacheName(name);
		const adapter = createCacheAdapter(this.storage, this.getCurrentTime, {
			...config,
			name: normalizedName,
		});
		this.caches.set(normalizedName, adapter);
		return adapter;
	}

	hasCache(name)
	{
		return this.caches.has(validateCacheName(name));
	}

	getCache(name)
	{
		const normalizedName = validateCacheName(name);
		const cache = this.caches.get(normalizedName);
		if (!cache)
		{
			throw new Error(`FrontendDataApi cache '${normalizedName}' is not registered.`);
		}

		return cache;
	}

	readCache(name)
	{
		return this.getCache(name).read();
	}

	writeCache(name, snapshot)
	{
		return this.getCache(name).write(snapshot);
	}

	deleteCache(name)
	{
		return this.getCache(name).delete();
	}

	clearCache(name)
	{
		return this.getCache(name).clear();
	}

	async readThroughCache(name, loader, options = {})
	{
		if (typeof loader !== 'function')
		{
			throw new TypeError('FrontendDataApi.readThroughCache requires a loader function.');
		}

		const force = options.force === true;
		if (!force)
		{
			const cachedSnapshot = this.readCache(name);
			if (cachedSnapshot)
			{
				return {
					snapshot: cachedSnapshot,
					source: 'cache',
				};
			}
		}

		const liveSnapshot = await loader();
		if (options.write !== false)
		{
			this.writeCache(name, liveSnapshot);
		}

		return {
			snapshot: liveSnapshot,
			source: 'live',
		};
	}

	invoke(operation, payload)
	{
		const method = this.rawApi?.[operation];
		if (typeof method !== 'function')
		{
			throw new Error(`FrontendDataApi raw operation '${operation}' is not available.`);
		}

		return payload === undefined ? method.call(this.rawApi) : method.call(this.rawApi, payload);
	}

	getSystemHardware()
	{
		return this.invoke('getSystemHardware');
	}

	getEffectCatalog()
	{
		return this.invoke('getEffectCatalog');
	}

	getPaletteCatalog()
	{
		return this.invoke('getPaletteCatalog');
	}

	getPresetKeys(startsWith)
	{
		return this.invoke('getPresetKeys', { startsWith });
	}

	getPresetValue(presetKey)
	{
		return this.invoke('getPresetValue', { presetKey });
	}

	setPresetValue(key, value)
	{
		return this.invoke('setPresetValue', { key, value });
	}

	removePresetValue(key)
	{
		return this.invoke('removePresetValue', { key });
	}

	getRenderingOutputs()
	{
		return this.invoke('getRenderingOutputs');
	}

	getRenderingOutputCapabilities(options = {})
	{
		if (options.useCache === false)
		{
			return this.invoke('getRenderingOutputCapabilities');
		}

		return this.readThroughCache(
			FrontendDataCacheKeys.OUTPUT_CAPABILITIES,
			() => this.invoke('getRenderingOutputCapabilities'),
			{ force: options.force === true }
		).then((result) => result.snapshot);
	}

	addRenderingOutput(output)
	{
		return this.invoke('addRenderingOutput', { output });
	}

	removeRenderingOutput(outputKey)
	{
		return this.invoke('removeRenderingOutput', { outputKey });
	}

	getRenderingSegmentsOverview()
	{
		return this.invoke('getRenderingSegmentsOverview');
	}

	getRenderingSegmentStates()
	{
		return this.invoke('getRenderingSegmentStates');
	}

	addRenderingSegmentDefinition(segment)
	{
		return this.invoke('addRenderingSegmentDefinition', { segment });
	}

	removeRenderingSegmentDefinition(segmentKey)
	{
		return this.invoke('removeRenderingSegmentDefinition', { segmentKey });
	}

	upsertRenderingSegmentState(payload)
	{
		return this.invoke('upsertRenderingSegmentState', payload);
	}

	removeRenderingSegmentState(segmentKey)
	{
		return this.invoke('removeRenderingSegmentState', { segmentKey });
	}

	applyRenderingDraft()
	{
		return this.invoke('applyRenderingDraft');
	}

	discardRenderingDraft()
	{
		return this.invoke('discardRenderingDraft');
	}
}

export function createFrontendDataApi(rawApi, options = {})
{
	return new FrontendDataApi(rawApi, options);
}