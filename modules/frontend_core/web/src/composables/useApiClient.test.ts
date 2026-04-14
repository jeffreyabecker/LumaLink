import { afterEach, describe, expect, it, vi } from 'vitest';

afterEach(() => {
    vi.resetModules();
    vi.restoreAllMocks();
});

describe('useApiClient', () => {
    it('reuses the same client promise across calls', async () => {
        const client = { marker: 'api-client' };
        const createApi = vi.fn(async () => client);

        vi.doMock('@src/api', () => ({
            createApi,
        }));

        const { useApiClient } = await import('./useApiClient');
        const first = useApiClient();
        const second = useApiClient();

        expect(first).toBe(second);
        await expect(first).resolves.toBe(client);
        expect(createApi).toHaveBeenCalledTimes(1);
    });
});