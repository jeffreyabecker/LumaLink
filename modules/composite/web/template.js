import '@modules/web_frontend/composite-parser/types.js';

/**
 * @returns {import('@modules/web_frontend/composite-parser/types.js').CompositeEffectSpec}
 */
export function createBlankCompositeSpec()
{
  return {
    id: '',
    displayName: 'Untitled Composite',
    description: '',
    tags: [],
    version: 1,
    abstractParameters: [],
    stages: [],
  };
}