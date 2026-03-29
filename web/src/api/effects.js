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
      displayName: 'ColorLoop',
      sourceModule: 'effects.core',
      description: 'Second demo entry showing select and boolean auto-mapped to radio controls.',
      tags: 'core,colorloop,palette',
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

const ControlCatalogEndpoint = '/api/control/catalog';
const EffectsCatalogMessageId = 'effects.catalog.get';
const DefaultEffectsEndpoint = '/api/effects';

function normalizeHttpAddressTemplate(addressTemplate)
{
  if (typeof addressTemplate !== 'string' || addressTemplate.length === 0)
  {
    return DefaultEffectsEndpoint;
  }

  if (addressTemplate.startsWith('/api/'))
  {
    return addressTemplate;
  }

  if (addressTemplate === '/api')
  {
    return '/api/';
  }

  if (addressTemplate.startsWith('/'))
  {
    return `/api${addressTemplate}`;
  }

  return `/api/${addressTemplate}`;
}

function findMessageRegistration(catalog, messageId)
{
  const messages = Array.isArray(catalog?.messages) ? catalog.messages : [];
  return messages.find((message) => message?.messageId === messageId) || null;
}

function findHttpGetBinding(registration)
{
  const bindings = Array.isArray(registration?.transportBindings) ? registration.transportBindings : [];
  return bindings.find((binding) => binding?.transportId === 'http' && binding?.bindingKind === 'rest.GET') || null;
}

function resolveEffectsCatalogEndpoint(catalog)
{
  const registration = findMessageRegistration(catalog, EffectsCatalogMessageId);
  const binding = findHttpGetBinding(registration);
  if (!binding)
  {
    return DefaultEffectsEndpoint;
  }

  return normalizeHttpAddressTemplate(binding.addressTemplate);
}

async function loadControlCatalog()
{
  const response = await fetch(ControlCatalogEndpoint, { headers: { Accept: 'application/json' } });
  if (!response.ok)
  {
    throw new Error(`HTTP ${response.status}`);
  }

  return response.json();
}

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
    parameters: Array.isArray(effect.parameters) ? effect.parameters.map(normalizeParameter) : []
  };
}

export async function loadEffectCatalog()
{
  try
  {
    const controlCatalog = await loadControlCatalog();
    const effectsEndpoint = resolveEffectsCatalogEndpoint(controlCatalog);

    const response = await fetch(effectsEndpoint, { headers: { Accept: 'application/json' } });
    if (!response.ok)
    {
      throw new Error(`HTTP ${response.status}`);
    }

    const payload = await response.json();
    return {
      source: 'live',
      endpointLabel: `${effectsEndpoint} (discovered via ${ControlCatalogEndpoint})`,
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