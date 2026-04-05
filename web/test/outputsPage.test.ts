import test from 'node:test';
import assert from 'node:assert/strict';

import { parseFieldValue, projectSchemaFields } from '@modules/web_frontend/settings/outputs/schema-fields';


test('projectSchemaFields converts output capability schema into flat editor descriptors', () => {
  const fields = projectSchemaFields(
    {
      type: 'ws2812',
      description: 'Addressable strip output.',
      resourceHints: ['pio'],
      configSchema: {
        type: 'object',
        required: ['pin'],
        properties: {
          pin: { type: 'integer', title: 'Pin', minimum: 0, default: 2 },
          invert: { type: 'boolean', title: 'Invert signal', default: false },
          colorOrder: { enum: ['rgb', 'grb'], title: 'Color order', default: 'grb' },
          transport: { type: 'object', title: 'Transport', default: { lanes: 1 } },
        },
      },
    },
    { invert: true }
  );

  assert.deepEqual(
    fields.map((field) => ({ id: field.id, input: field.input, value: field.value })),
    [
      { id: 'pin', input: 'number', value: 2 },
      { id: 'invert', input: 'checkbox', value: true },
      { id: 'colorOrder', input: 'select', value: 'grb' },
      { id: 'transport', input: 'textarea', value: { lanes: 1 } },
    ]
  );
  assert.match(fields[0].description, /Required\./);
});

test('parseFieldValue preserves scalar types and rejects invalid JSON textarea input', () => {
  const numberField = {
    id: 'pin',
    label: 'Pin',
    description: '',
    input: 'number',
    schemaType: 'integer',
    value: 2,
    textValue: '2',
  } as const;
  const objectField = {
    id: 'transport',
    label: 'Transport',
    description: '',
    input: 'textarea',
    schemaType: 'object',
    value: { lanes: 1 },
    textValue: '{"lanes":1}',
  } as const;

  assert.equal(parseFieldValue(numberField, '7'), 7);
  assert.deepEqual(parseFieldValue(objectField, '{"lanes":2}'), { lanes: 2 });
  assert.throws(() => parseFieldValue(objectField, '{bad'), /Enter valid JSON/);
});