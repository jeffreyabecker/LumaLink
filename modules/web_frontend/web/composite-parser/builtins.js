/** @typedef {import('./types.js').LookupChoice} LookupChoice */
/** @typedef {{ choices?: Array<LookupChoice>, builtInType?: string }} LookupDescriptor */

const BuiltInLookupChoices = Object.freeze({
  waveform: Object.freeze([
    Object.freeze({ displayName: 'Sine', value: 'sine' }),
    Object.freeze({ displayName: 'Triangle', value: 'triangle' }),
    Object.freeze({ displayName: 'Saw', value: 'saw' }),
    Object.freeze({ displayName: 'Pulse', value: 'pulse' }),
    Object.freeze({ displayName: 'Eased Breathe', value: 'eased_breathe' }),
  ]),
});

/**
 * @param {LookupChoice} choice
 * @returns {LookupChoice}
 */
function cloneChoice(choice)
{
  return {
    displayName: String(choice.displayName ?? ''),
    value: typeof choice.value === 'number' ? choice.value : String(choice.value ?? ''),
  };
}

/**
 * @returns {Array<string>}
 */
export function listBuiltInLookupTypes()
{
  return Object.keys(BuiltInLookupChoices);
}

/**
 * @param {LookupDescriptor | null | undefined} descriptor
 * @returns {Array<LookupChoice> | null}
 */
export function resolveLookupChoices(descriptor)
{
  if (Array.isArray(descriptor?.choices))
  {
    return descriptor.choices.map(cloneChoice);
  }

  if (typeof descriptor?.builtInType !== 'string' || descriptor.builtInType.length === 0)
  {
    return null;
  }

  const choices = BuiltInLookupChoices[descriptor.builtInType];
  return Array.isArray(choices) ? choices.map(cloneChoice) : null;
}