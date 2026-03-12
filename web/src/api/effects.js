const demoCatalog = {
  source: 'demo',
  endpointLabel: '/api/effects unavailable',
  effects: [
    {
      id: 'effects.core.breathe',
      displayName: 'Breathe',
      sourceModule: 'effects.core',
      description: 'Demo catalog entry used when the live HTTP endpoint is not available.',
      tags: 'core,breathe,palette',
      palette: {
        required: true,
        applicationMode: 'blend-with-parameters',
        allowsPaletteSelection: true
      },
      parameters: [
        {
          id: 'speed',
          displayName: 'Speed',
          icon: 'gauge',
          valueType: 'integer',
          controlType: 'slider',
          initialValue: 64,
          minValue: 1,
          maxValue: 255,
          unit: 'ticks',
          options: []
        },
        {
          id: 'bias',
          displayName: 'Bias',
          icon: 'blend',
          valueType: 'float',
          controlType: 'numeric',
          initialValue: 0.45,
          minValue: 0,
          maxValue: 1,
          unit: 'ratio',
          options: []
        },
        {
          id: 'accentColor',
          displayName: 'Accent Color',
          icon: 'palette',
          valueType: 'color',
          controlType: 'color-picker',
          initialValue: '#ff7a00',
          minValue: 0,
          maxValue: 0,
          options: []
        },
        {
          id: 'mode',
          displayName: 'Mode',
          icon: 'switches',
          valueType: 'enum',
          controlType: 'radio',
          initialValue: 'steady',
          minValue: 0,
          maxValue: 0,
          options: [
            { id: 'steady', displayName: 'Steady' },
            { id: 'pulse', displayName: 'Pulse' },
            { id: 'elastic', displayName: 'Elastic' }
          ]
        }
      ]
    },
    {
      id: 'effects.core.colorloop',
      displayName: 'Colorloop',
      sourceModule: 'effects.core',
      description: 'Second demo entry showing select and boolean auto-mapped to radio controls.',
      tags: 'core,colorloop,palette',
      palette: {
        required: true,
        applicationMode: 'sample-only',
        allowsPaletteSelection: true
      },
      parameters: [
        {
          id: 'hueStep',
          displayName: 'Hue Step',
          icon: 'sun',
          valueType: 'integer',
          controlType: 'slider',
          initialValue: 12,
          minValue: 1,
          maxValue: 64,
          unit: 'deg',
          options: []
        },
        {
          id: 'mirrorMode',
          displayName: 'Mirror Mode',
          icon: 'flip-horizontal',
          valueType: 'enum',
          controlType: 'select',
          initialValue: 'none',
          minValue: 0,
          maxValue: 0,
          options: [
            { id: 'none', displayName: 'None' },
            { id: 'half', displayName: 'Half' },
            { id: 'full', displayName: 'Full' },
            { id: 'alternate', displayName: 'Alternate' }
          ]
        },
        {
          id: 'reverse',
          displayName: 'Reverse',
          icon: 'arrow-left-right',
          valueType: 'boolean',
          controlType: 'auto',
          initialValue: false,
          minValue: 0,
          maxValue: 1,
          options: []
        }
      ]
    }
  ]
};

function normalizeParameter(parameter)
{
  return {
    id: parameter.id || '',
    displayName: parameter.displayName || parameter.id || 'Parameter',
    icon: parameter.icon || '',
    valueType: parameter.valueType || 'integer',
    controlType: parameter.controlType || 'auto',
    initialValue: parameter.initialValue,
    minValue: parameter.minValue,
    maxValue: parameter.maxValue,
    unit: parameter.unit || '',
    options: Array.isArray(parameter.options) ? parameter.options : []
  };
}

function normalizeEffect(effect)
{
  return {
    id: effect.id || '',
    displayName: effect.displayName || effect.id || 'Unnamed Effect',
    sourceModule: effect.sourceModule || 'unknown',
    description: effect.description || '',
    tags: effect.tags || '',
    palette: effect.palette || {},
    parameters: Array.isArray(effect.parameters) ? effect.parameters.map(normalizeParameter) : []
  };
}

export async function loadEffectCatalog()
{
  try
  {
    const response = await fetch('/api/effects', { headers: { Accept: 'application/json' } });
    if (!response.ok)
    {
      throw new Error(`HTTP ${response.status}`);
    }

    const payload = await response.json();
    return {
      source: 'live',
      endpointLabel: '/api/effects',
      effects: Array.isArray(payload.effects) ? payload.effects.map(normalizeEffect) : []
    };
  }
  catch
  {
    return {
      ...demoCatalog,
      effects: demoCatalog.effects.map(normalizeEffect)
    };
  }
}