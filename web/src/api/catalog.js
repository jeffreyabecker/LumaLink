const ApiPrefix = '/api';
const CatalogEndpoint = `${ApiPrefix}/control/catalog`;

class HttpApiError extends Error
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

function toKebabCase(segment)
{
  return segment.replace(/([A-Z])/g, (m) => `-${m.toLowerCase()}`);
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

function buildUrlWithQuery(addressTemplate, payload, parameters)
{
  const base = normalizeAddress(addressTemplate);
  const queryParams = new URLSearchParams();

  for (const param of parameters ?? [])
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

function httpMethodFromBindingKind(bindingKind)
{
  switch (bindingKind)
  {
    case 'rest.GET':    return 'GET';
    case 'rest.POST':   return 'POST';
    case 'rest.PUT':    return 'PUT';
    case 'rest.DELETE': return 'DELETE';
    default: throw new Error(`Unsupported binding kind: ${bindingKind}`);
  }
}

async function dispatchHttpBinding(binding, payload)
{
  const method = httpMethodFromBindingKind(binding.bindingKind);
  const isGet = method === 'GET';
  const url = buildUrlWithQuery(binding.addressTemplate, payload, binding.parameters);

  const headers = { Accept: 'application/json' };
  let body;

  if (!isGet)
  {
    headers['Content-Type'] = 'application/json';
    body = JSON.stringify(payload ?? {});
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

function findHttpBinding(message)
{
  return (message.transportBindings ?? []).find((b) => b.transportId === 'http') ?? null;
}

function buildProxy(messages, pathParts)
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
      return buildProxy(messages, [...pathParts, prop]);
    },

    apply(_, __, args)
    {
      const messageId = pathParts.map(toKebabCase).join('.');
      const message = messages.find((m) => m.messageId === messageId);

      if (!message)
      {
        return Promise.reject(new Error(`Unknown message id: ${messageId}`));
      }

      const binding = findHttpBinding(message);
      if (!binding)
      {
        return Promise.reject(new Error(`No HTTP binding for message: ${messageId}`));
      }

      return dispatchHttpBinding(binding, args[0] ?? {});
    },
  });
}

/**
 * Fetches the control catalog from the device and returns a Proxy-based API
 * surface whose methods map 1:1 to registered message ids.
 *
 * Message ids are addressed as camelCase property chains. For example:
 *   rendering.segment-state.effect-stage.set  →  api.rendering.segmentState.effectStage.set(payload)
 *
 * Each method returns a Promise resolving to the parsed JSON response, or null
 * for 204 No Content responses.
 */
export async function createApi()
{
  const response = await fetch(CatalogEndpoint, { headers: { Accept: 'application/json' } });

  if (!response.ok)
  {
    throw new Error(`Failed to load control catalog: HTTP ${response.status}`);
  }

  const catalog = await response.json();
  const messages = Array.isArray(catalog.messages) ? catalog.messages : [];
  return buildProxy(messages, []);
}
