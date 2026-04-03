// AUTO-GENERATED wrapper for the API manifest.
// This file is the stable import point used by the web app.

import { createApiFromManifest } from './catalog-runtime.js';

let catalogApiManifest = {};

async function loadGeneratedManifest()
{
  if (catalogApiManifest && Object.keys(catalogApiManifest).length > 0)
  {
    return catalogApiManifest;
  }

  try
  {
    const module = await import('./generated-manifest.js');
    catalogApiManifest = module.catalogApiManifest || {};
  }
  catch
  {
    catalogApiManifest = {};
  }

  return catalogApiManifest;
}

async function _buildManifestFromSpec(spec)
{
  const manifest = {};
  const components = ((spec.components) || {}).parameters || {};
  for (const [path, pathItem] of Object.entries(spec.paths || {}))
  {
    if (!pathItem || typeof pathItem !== 'object') continue;
    for (const method of ['get','post','put','delete'])
    {
      const operation = pathItem[method];
      if (!operation || typeof operation !== 'object') continue;
      const operationId = operation.operationId || `${method}_${path}`;
      const messageId = ((operation['x-picoled-derived-from'] || {}).messageId) || '';
      const parameters = [];
      const allParams = [].concat(pathItem.parameters || [], operation.parameters || []);
      for (const param of allParams)
      {
        let resolved = param;
        if (param && typeof param === 'object' && param['$ref'])
        {
          const ref = param['$ref'];
          const prefix = '#/components/parameters/';
          if (ref.startsWith(prefix)) resolved = components[ref.substring(prefix.length)];
        }
        if (!resolved || !resolved.in || !resolved.name) continue;
        if (!['path','query'].includes(resolved.in)) continue;
        parameters.push({ sourceKind: resolved.in, sourceName: resolved.name, payloadField: resolved.name });
      }
      manifest[operationId] = {
        operationId,
        proxyPath: (messageId ? messageId.split('.').map(p => p.replace(/[-_]/g, '-').split('-').map((s,i)=> i===0 ? s : s[0].toUpperCase()+s.slice(1)).join('')).join('.') : (operationId)),
        bindingKind: `rest.${method.toUpperCase()}`,
        addressTemplate: path,
        parameters,
        hasBody: !!operation.requestBody,
      };
    }
  }

  return manifest;
}

export async function createApi(options = {})
{
  await loadGeneratedManifest();

  if (!catalogApiManifest || Object.keys(catalogApiManifest).length === 0)
  {
    try {
      const resp = await fetch('/generated/http-openapi.json');
      if (resp.ok)
      {
        const spec = await resp.json();
        catalogApiManifest = await _buildManifestFromSpec(spec);
      }
    }
    catch (e) {
      // fall back to empty manifest
      catalogApiManifest = {};
    }
  }

  return createApiFromManifest(catalogApiManifest, options);
}

export { catalogApiManifest };
