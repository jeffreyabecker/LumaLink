export interface BasicStorageApi
{
    getItem(key: string): string | null;
    setItem(key: string, value: string): void;
    removeItem(key: string): void;
}

export interface EnumerableStorageApi extends BasicStorageApi
{
    key(index: number): string | null;
    length: number;
}

export interface StorageCacheRecord<TSnapshot>
{
    snapshot: TSnapshot;
    expiresAt: number;
}

export interface StorageCacheOptions<TSnapshot>
{
    ttlMs?: number;
    getCurrentTime?: () => number;
}

function hasBasicStorageApi(storage: unknown): storage is BasicStorageApi
{
    return Boolean(storage)
        && typeof (storage as BasicStorageApi).getItem === 'function'
        && typeof (storage as BasicStorageApi).setItem === 'function'
        && typeof (storage as BasicStorageApi).removeItem === 'function';
}

function hasEnumerableStorageApi(storage: unknown): storage is EnumerableStorageApi
{
    return hasBasicStorageApi(storage)
        && typeof (storage as EnumerableStorageApi).key === 'function'
        && Number.isInteger((storage as EnumerableStorageApi).length);
}

export class StorageCache<TSnapshot, TStorage extends BasicStorageApi | null | undefined = BasicStorageApi>
{
    readonly storage: TStorage;
    readonly keyPrefix: string;
    readonly options: {
        ttlMs: number;
        getCurrentTime: () => number;
    };

    constructor(storage: TStorage, keyPrefix: string, options: StorageCacheOptions<TSnapshot> = {})
    {
        this.storage = storage;
        this.keyPrefix = keyPrefix;
        this.options = {
            ttlMs: 5 * 60 * 1000,
            getCurrentTime: options.getCurrentTime ?? (() => Date.now()),
            ...options,
        };
    }

    get(key: string): TSnapshot | null
    {
        if (!hasBasicStorageApi(this.storage))
        {
            return null;
        }

        const cacheKey = `${this.keyPrefix}:${key}`;
        try
        {
            const rawValue = this.storage.getItem(cacheKey);
            if (!rawValue)
            {
                return null;
            }

            const parsed = JSON.parse(rawValue) as Partial<StorageCacheRecord<TSnapshot>> | null;
            if (!parsed || typeof parsed !== 'object')
            {
                return null;
            }

            if (!Number.isInteger(parsed.expiresAt) || parsed.expiresAt <= this.options.getCurrentTime())
            {
                this.storage.removeItem(cacheKey);
                return null;
            }

            return parsed.snapshot as TSnapshot;
        }
        catch
        {
            return null;
        }
    }

    set(key: string, snapshot: TSnapshot): boolean
    {
        if (!hasBasicStorageApi(this.storage))
        {
            return false;
        }

        const cacheKey = `${this.keyPrefix}:${key}`;
        const expiresAt = this.options.getCurrentTime() + this.options.ttlMs;
        const cacheValue = JSON.stringify({ snapshot, expiresAt } satisfies StorageCacheRecord<TSnapshot>);
        try
        {
            this.storage.setItem(cacheKey, cacheValue);
            return true;
        }
        catch
        {
            return false;
        }
    }

    delete(key: string): boolean
    {
        if (!hasBasicStorageApi(this.storage))
        {
            return false;
        }

        const cacheKey = `${this.keyPrefix}:${key}`;
        try
        {
            this.storage.removeItem(cacheKey);
            return true;
        }
        catch
        {
            return false;
        }
    }

    clear(): boolean
    {
        if (!hasEnumerableStorageApi(this.storage))
        {
            return false;
        }

        const prefix = `${this.keyPrefix}:`;
        try
        {
            for (let index = this.storage.length - 1; index >= 0; index -= 1)
            {
                const key = this.storage.key(index);
                if (key && key.startsWith(prefix))
                {
                    this.storage.removeItem(key);
                }
            }

            return true;
        }
        catch
        {
            return false;
        }
    }
}