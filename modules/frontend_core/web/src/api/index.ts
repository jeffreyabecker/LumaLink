import {
  GeneratedApiClient,
  createGeneratedApi,
  type GeneratedApiClientOptions,
} from './generated-client';

export type ApiClient = GeneratedApiClient;

const TemporaryApiRootUrl = 'http://localhost:6402/api/';

function resolveApiUrl(input: string | URL)
{
  const rawUrl = String(input);
  if (/^https?:\/\//i.test(rawUrl))
  {
    return rawUrl;
  }

  let relativePath = rawUrl;
  if (relativePath.startsWith('/api/'))
  {
    relativePath = relativePath.slice('/api/'.length);
  }
  else if (relativePath.startsWith('api/'))
  {
    relativePath = relativePath.slice('api/'.length);
  }
  else if (relativePath.startsWith('/'))
  {
    relativePath = relativePath.slice(1);
  }

  return new URL(relativePath, TemporaryApiRootUrl).toString();
}

export async function createApi(options: GeneratedApiClientOptions = {})
{
  const fetchImpl = options.fetchImpl ?? globalThis.fetch?.bind(globalThis);
  const wrappedFetch = typeof fetchImpl === 'function'
    ? ((input: RequestInfo | URL, init?: RequestInit) => {
      if (typeof input === 'string' || input instanceof URL)
      {
        return fetchImpl(resolveApiUrl(input), init);
      }

      return fetchImpl(input, init);
    }) as typeof fetch
    : fetchImpl;

  return createGeneratedApi({
    ...options,
    fetchImpl: wrappedFetch,
  });
}
