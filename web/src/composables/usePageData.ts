import { readonly, ref } from 'vue';

export type PageDataStatus = 'loading' | 'ready' | 'error';

export interface UsePageDataOptions<TResult>
{
    onSuccess?: (result: TResult) => void;
    onError?: (error: unknown) => void;
}

export function usePageData<TResult, TArgs extends unknown[] = []>(
    loader: (...args: TArgs) => Promise<TResult>,
    options: UsePageDataOptions<TResult> = {},
)
{
    const status = ref<PageDataStatus>('loading');
    const error = ref<string | null>(null);
    const lastValue = ref<TResult | null>(null);

    async function load(...args: TArgs)
    {
        status.value = 'loading';
        error.value = null;

        try
        {
            const result = await loader(...args);
            lastValue.value = result;
            status.value = 'ready';
            options.onSuccess?.(result);
            return result;
        }
        catch (nextError)
        {
            error.value = nextError instanceof Error ? nextError.message : String(nextError);
            status.value = 'error';
            options.onError?.(nextError);
            throw nextError;
        }
    }

    return {
        status: readonly(status),
        error: readonly(error),
        lastValue: readonly(lastValue),
        load,
    };
}