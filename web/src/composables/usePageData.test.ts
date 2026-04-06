import { describe, expect, it, vi } from 'vitest';

import { usePageData } from './usePageData';

describe('usePageData', () => {
    it('tracks successful loads', async () => {
        const onSuccess = vi.fn();
        const loader = vi.fn(async (value: string) => ({ value }));
        const pageData = usePageData(loader, { onSuccess });

        await expect(pageData.load('outputs')).resolves.toEqual({ value: 'outputs' });

        expect(loader).toHaveBeenCalledWith('outputs');
        expect(pageData.status.value).toBe('ready');
        expect(pageData.error.value).toBeNull();
        expect(pageData.lastValue.value).toEqual({ value: 'outputs' });
        expect(onSuccess).toHaveBeenCalledWith({ value: 'outputs' });
    });

    it('tracks failed loads', async () => {
        const onError = vi.fn();
        const loader = vi.fn(async () => {
            throw new Error('Broken');
        });
        const pageData = usePageData(loader, { onError });

        await expect(pageData.load()).rejects.toThrow('Broken');

        expect(pageData.status.value).toBe('error');
        expect(pageData.error.value).toBe('Broken');
        expect(onError).toHaveBeenCalled();
    });
});