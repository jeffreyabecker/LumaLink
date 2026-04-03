const ApiPrefix = '/api';

export class HttpApiError extends Error
{
  constructor(method, url, status, details = null)
  {
    const code = typeof details?.code === 'string' && details.code.length > 0
      ? ` ${details.code}`
      : '';
    const message = typeof details?.message === 'string' && details.message.length > 0
      ? `: ${details.message}`
      : '';
    super(`${method} ${url} -> HTTP ${status}${code}${message}`);
    this.name = 'HttpApiError';
    this.method = method;
    this.url = url;
    this.status = status;
    this.code = details?.code ?? null;
    this.responseMessage = details?.message ?? null;
    this.details = details;
  }
}

function normalizeAddress(addressTemplate)
{
  if (typeof addressTemplate !== 'string' || addressTemplate.length === 0)
  {
    return '';
  }

  if (addressTemplate.startsWith('/api/') || addressTemplate === '/api')
  {
    return addressTemplate;
  }

  if (addressTemplate.startsWith('/'))
  {
    return `${ApiPrefix}${addressTemplate}`;
  }

  return `${ApiPrefix}/${addressTemplate}`;
}

function replacePathParameters(addressTemplate, payload, parameters)
{
  let address = normalizeAddress(addressTemplate);

  for (const param of parameters)
  {
    if (param.sourceKind !== 'path')
    {
      continue;
    }

    const value = payload?.[param.payloadField];
    if (value === undefined || value === null || String(value).length === 0)
    {
      throw new Error(`Missing path parameter: ${param.payloadField}`);
    }

    address = address.replace(`{${param.sourceName}}`, encodeURIComponent(String(value)));
  }

  return address;
}

function buildUrlWithQuery(addressTemplate, payload, parameters, method)
{
  const queryParams = new URLSearchParams();
  const parameterList = Array.isArray(parameters) ? parameters : [];
  const base = replacePathParameters(addressTemplate, payload, parameterList);

  if (parameterList.length === 0 && (method === 'GET' || method === 'DELETE'))
  {
    for (const [key, value] of Object.entries(payload ?? {}))
    {
      if (value !== undefined && value !== null)
      {
        queryParams.set(key, String(value));
      }
    }
  }

  for (const param of parameterList)
  {
    if (param.sourceKind === 'query')
    {
      const val = payload?.[param.payloadField];
      if (val !== undefined && val !== null)
      {
        queryParams.set(param.sourceName, String(val));
      }
    }
  }

  const qs = queryParams.toString();
  return qs ? `${base}?${qs}` : base;
}

function buildRequestBody(payload, parameters)
{
  const parameterList = Array.isArray(parameters) ? parameters : [];
  const excludedFields = new Set(parameterList.map((param) => param.payloadField));
  const body = {};

  for (const [key, value] of Object.entries(payload ?? {}))
  {
    if (!excludedFields.has(key))
    {
      body[key] = value;
    }
  }

  return JSON.stringify(body);
}

function httpMethodFromBindingKind(bindingKind)
{
  switch (bindingKind)
  {
    case 'rest.GET':
      return 'GET';
    case 'rest.POST':
      return 'POST';
    case 'rest.PUT':
      return 'PUT';
    case 'rest.DELETE':
      return 'DELETE';
    default:
      throw new Error(`Unsupported binding kind: ${bindingKind}`);
  }
}

async function dispatchHttpBinding(binding, payload)
{
  const method = httpMethodFromBindingKind(binding.bindingKind);
  const url = buildUrlWithQuery(binding.addressTemplate, payload, binding.parameters, method);

  const headers = { Accept: 'application/json' };
  let body;

  if (binding.hasBody)
  {
    headers['Content-Type'] = 'application/json';
    body = buildRequestBody(payload, binding.parameters);
  }

  const response = await fetch(url, { method, headers, body });

  if (!response.ok)
  {
    let details = null;

    try
    {
      details = await response.json();
    }
    catch
    {
      details = null;
    }

    throw new HttpApiError(method, url, response.status, details);
  }

  if (response.status === 204 || binding.successSemantic === 'http.204')
  {
    return null;
  }

  return response.json();
}

function buildProxy(entriesByPath, pathParts)
{
  return new Proxy(function () {}, {
    get(_, prop)
    {
      if (prop === 'then')
      {
        return undefined;
      }

      if (typeof prop !== 'string')
      {
        return undefined;
      }

      return buildProxy(entriesByPath, [...pathParts, prop]);
    },

    apply(_, __, args)
    {
      const proxyPath = pathParts.join('.');
      const entry = entriesByPath.get(proxyPath);

      if (!entry)
      {
        return Promise.reject(new Error(`Unknown API path: ${proxyPath}`));
      }

      return dispatchHttpBinding(entry, args[0] ?? {});
    },
  });
}

export function createApiFromManifest(manifest)
{
  const entriesByPath = new Map();

  for (const entry of Object.values(manifest ?? {}))
  {
    if (!entry || typeof entry.proxyPath !== 'string' || !entry.proxyPath)
    {
      continue;
    }

    entriesByPath.set(entry.proxyPath, {
      ...entry,
      parameters: Array.isArray(entry.parameters) ? entry.parameters : [],
      successSemantic: entry.successSemantic ?? 'http.200',
    });
  }

  return buildProxy(entriesByPath, []);
}