import * as Spec from './spec.js';

// Default export: factory that builds API proxy from spec
export function createApi(options) {
  return Spec.createApi(options);
}

export const apiSpec = Spec.catalogApiManifest || {};
