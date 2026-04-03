export let apiSpec = {};

function buildUrl(addressTemplate, parameters, payload)
{
  const values = payload && typeof payload === 'object' ? payload : {};
  const pathParameters = (parameters || []).filter((parameter) => parameter?.sourceKind === 'path');
  const queryParameters = (parameters || []).filter((parameter) => parameter?.sourceKind === 'query');

  let path = String(addressTemplate || '');
  for (const parameter of pathParameters)
  {
    const fieldName = parameter.payloadField || parameter.sourceName;
    const rawValue = values[fieldName];
    path = path.replace(`{${parameter.sourceName}}`, encodeURIComponent(String(rawValue ?? '')));
  }

  const search = new URLSearchParams();
  for (const parameter of queryParameters)
  {
    const fieldName = parameter.payloadField || parameter.sourceName;
    const rawValue = values[fieldName];
    if (rawValue === undefined || rawValue === null || rawValue === '')
    {
      continue;
    }

    search.set(parameter.sourceName, String(rawValue));
  }

  const query = search.toString();
  return query ? `${path}?${query}` : path;
}

async function readResponse(response)
{
  if (response.status === 204)
  {
    return null;
  }

  const contentType = response.headers?.get?.('content-type') || '';
  if (contentType.includes('application/json') || (!contentType && typeof response.json === 'function'))
  {
    return response.json();
  }

  return response.text();
}

function createOperationInvoker(operation, fetchImpl)
{
  return async function invoke(payload = {})
  {
    const method = String(operation.bindingKind || 'rest.GET').split('.').pop() || 'GET';
    const url = buildUrl(operation.addressTemplate, operation.parameters, payload);
    const init = {
      method,
      headers: {
        Accept: 'application/json',
      },
    };

    if (operation.hasBody)
    {
      init.headers['Content-Type'] = 'application/json';
      init.body = JSON.stringify(payload ?? {});
    }

    const response = await fetchImpl(url, init);
    if (!response.ok)
    {
      let detail = '';
      try
      {
        const body = await readResponse(response);
        detail = typeof body === 'string' ? body : JSON.stringify(body);
      }
      catch
      {
        detail = '';
      }

      const error = new Error(`${method} ${url} -> HTTP ${response.status}${detail ? `: ${detail}` : ''}`);
      error.status = response.status;
      throw error;
    }

    return readResponse(response);
  };
}

function assignOperation(root, proxyPath, invoker)
{
  const segments = String(proxyPath || '').split('.').filter(Boolean);
  if (segments.length === 0)
  {
    return;
  }

  let cursor = root;
  for (let index = 0; index < segments.length - 1; index += 1)
  {
    const segment = segments[index];
    cursor[segment] = cursor[segment] || {};
    cursor = cursor[segment];
  }

  cursor[segments[segments.length - 1]] = invoker;
}

function createApiFromManifest(manifest, options = {})
{
  const fetchImpl = options.fetchImpl || globalThis.fetch?.bind(globalThis);
  if (typeof fetchImpl !== 'function')
  {
    throw new Error('createApi requires a fetch implementation.');
  }

  const api = {};
  for (const operation of Object.values(manifest || {}))
  {
    if (!operation || typeof operation.proxyPath !== 'string' || !operation.proxyPath)
    {
      continue;
    }

    assignOperation(api, operation.proxyPath, createOperationInvoker(operation, fetchImpl));
  }

  return api;
}

async function loadGeneratedManifest()
{
  if (apiSpec && Object.keys(apiSpec).length > 0)
  {
    return apiSpec;
  }

  try
  {
    const module = await import('./generated-manifest.js');
    apiSpec = module.catalogApiManifest || {};
  }
  catch
  {
    apiSpec = {};
  }

  return apiSpec;
}

export async function createApi(options = {})
{
  await loadGeneratedManifest();

  return createApiFromManifest(apiSpec, options);
}
