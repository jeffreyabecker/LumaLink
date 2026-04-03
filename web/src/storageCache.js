function hasBasicStorageApi(storage)
{
  return Boolean(storage)
    && typeof storage.getItem === 'function'
    && typeof storage.setItem === 'function'
        && typeof storage.removeItem === 'function';
}

function hasEnumerableStorageApi(storage)
{
    return hasBasicStorageApi(storage)
        && typeof storage.key === 'function'
        && Number.isInteger(storage.length);
}


export class StorageCache {

    constructor(storage, keyPrefix, options = {}) {
        this.storage = storage;
        this.keyPrefix = keyPrefix;
        this.options = Object.assign({
            ttlMs: 5 * 60 * 1000, // Default TTL of 5 minutes
            validator: (x) => true, // Default validator that accepts any snapshot
            getCurrentTime: () => Date.now(), // Default function to get current time
        }, options);
    }
    get(key){
        if (!hasBasicStorageApi(this.storage)) {
            return null;
        }
        const cacheKey = `${this.keyPrefix}:${key}`;
        try {
            const rawValue = this.storage.getItem(cacheKey);
            if (!rawValue) {
                return null;
            }
            const parsed = JSON.parse(rawValue);
            if (!parsed || typeof parsed !== 'object') {
                return null;
            }
            if (!Number.isInteger(parsed.expiresAt) || parsed.expiresAt <= this.options.getCurrentTime()) {
                this.storage.removeItem(cacheKey);
                return null;
            }
            return this.options.validator(parsed.snapshot) ? parsed.snapshot : null;
        } catch {
            return null;
        }
    }
    set(key, snapshot){
        if (!hasBasicStorageApi(this.storage)) {
            return false;
        }
        const cacheKey = `${this.keyPrefix}:${key}`;
        if (!this.options.validator(snapshot)) {
            return false;
        }
        const expiresAt = this.options.getCurrentTime() + this.options.ttlMs;
        const cacheValue = JSON.stringify({ snapshot, expiresAt });
        try {
            this.storage.setItem(cacheKey, cacheValue);
            return true;
        } catch {
            return false;
        }
    }
    delete(key){
        if (!hasBasicStorageApi(this.storage)) {
            return false;
        }
        const cacheKey = `${this.keyPrefix}:${key}`;
        try {
            this.storage.removeItem(cacheKey);
            return true;
        } catch {
            return false;
        }   
    }
    clear(){
        if (!hasEnumerableStorageApi(this.storage)) {
            return false;
        }
        const prefix = `${this.keyPrefix}:`;
        try {
            for (let i = this.storage.length - 1; i >= 0; i--) {
                const key = this.storage.key(i);
                if (key && key.startsWith(prefix)) {
                    this.storage.removeItem(key);
                }
            }
            return true;
        } catch {
            return false;
        }   
    }

}