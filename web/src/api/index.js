import * as Spec from './spec.js';

// Default export: factory that builds API proxy from spec
export function createApi() {
  return Spec.createApi();
}

export const apiSpec = Spec.catalogApiManifest || {};
