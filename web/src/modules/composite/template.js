import './types.js';

/**
 * @returns {import('./types.js').CompositeEffectSpec}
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