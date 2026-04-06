import { createApi, type ApiClient } from '@src/api';

let apiClientPromise: Promise<ApiClient> | null = null;

export function useApiClient()
{
    apiClientPromise = apiClientPromise ?? createApi();
    return apiClientPromise;
}