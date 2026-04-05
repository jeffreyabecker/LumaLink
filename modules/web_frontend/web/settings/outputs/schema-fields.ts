import type { OutputCapability, ScalarValue } from '@shell/api/generated-client';

export interface OutputFieldOption {
  label: string;
  value: string;
}

export interface OutputFieldDescriptor {
  id: string;
  label: string;
  description: string;
  input: 'text' | 'number' | 'checkbox' | 'select' | 'textarea';
  schemaType: string;
  value: ScalarValue;
  textValue: string;
  min?: number;
  max?: number;
  step?: number;
  options?: OutputFieldOption[];
}

export function projectSchemaFields(capability: OutputCapability | null, draftConfig: Record<string, unknown>)
{
  if (!capability || typeof capability.configSchema !== 'object' || capability.configSchema === null)
  {
    return [] as OutputFieldDescriptor[];
  }

  const schema = capability.configSchema as {
    properties?: Record<string, Record<string, unknown>>;
    required?: string[];
  };
  const properties = schema.properties ?? {};
  const required = new Set(schema.required ?? []);
  const descriptors: OutputFieldDescriptor[] = [];

  for (const [fieldId, fieldSchema] of Object.entries(properties))
  {
    const schemaType = typeof fieldSchema.type === 'string'
      ? fieldSchema.type
      : Array.isArray(fieldSchema.type)
        ? String(fieldSchema.type[0] ?? 'string')
        : 'string';
    const enumValues = Array.isArray(fieldSchema.enum) ? fieldSchema.enum : null;
    const fallbackValue = fieldSchema.default !== undefined
      ? fieldSchema.default as ScalarValue
      : schemaType === 'boolean'
        ? false
        : schemaType === 'integer' || schemaType === 'number'
          ? 0
          : schemaType === 'array'
            ? []
            : schemaType === 'object'
              ? {}
              : enumValues?.[0] as ScalarValue ?? '';
    const value = fieldId in draftConfig ? draftConfig[fieldId] as ScalarValue : fallbackValue;
    const descriptor: OutputFieldDescriptor = {
      id: fieldId,
      label: typeof fieldSchema.title === 'string' && fieldSchema.title.length > 0 ? fieldSchema.title : fieldId,
      description: [
        typeof fieldSchema.description === 'string' ? fieldSchema.description : '',
        required.has(fieldId) ? 'Required.' : '',
      ].filter(Boolean).join(' '),
      input: enumValues
        ? 'select'
        : schemaType === 'boolean'
          ? 'checkbox'
          : schemaType === 'integer' || schemaType === 'number'
            ? 'number'
            : schemaType === 'array' || schemaType === 'object'
              ? 'textarea'
              : 'text',
      schemaType,
      value,
      textValue: schemaType === 'array' || schemaType === 'object'
        ? JSON.stringify(value ?? fallbackValue, null, 2)
        : enumValues
          ? JSON.stringify(value)
          : String(value ?? ''),
    };

    if (descriptor.input === 'number')
    {
      if (typeof fieldSchema.minimum === 'number')
      {
        descriptor.min = fieldSchema.minimum;
      }
      if (typeof fieldSchema.maximum === 'number')
      {
        descriptor.max = fieldSchema.maximum;
      }
      descriptor.step = schemaType === 'integer' ? 1 : 0.01;
    }

    if (descriptor.input === 'select')
    {
      descriptor.options = enumValues?.map((option) => ({
        label: String(option),
        value: JSON.stringify(option),
      }));
    }

    descriptors.push(descriptor);
  }

  return descriptors;
}

export function parseFieldValue(field: OutputFieldDescriptor, rawValue: string | boolean)
{
  if (field.input === 'checkbox')
  {
    return Boolean(rawValue);
  }

  if (field.input === 'number')
  {
    const numeric = field.schemaType === 'integer'
      ? Number.parseInt(String(rawValue), 10)
      : Number.parseFloat(String(rawValue));

    if (Number.isNaN(numeric))
    {
      throw new Error(`Enter a valid number for ${field.label}.`);
    }

    return numeric;
  }

  if (field.input === 'select')
  {
    return JSON.parse(String(rawValue)) as ScalarValue;
  }

  if (field.input === 'textarea')
  {
    try
    {
      return JSON.parse(String(rawValue)) as ScalarValue;
    }
    catch
    {
      throw new Error(`Enter valid JSON for ${field.label}.`);
    }
  }

  return String(rawValue);
}