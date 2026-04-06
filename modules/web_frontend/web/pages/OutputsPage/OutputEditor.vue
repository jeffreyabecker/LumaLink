<script setup lang="ts">
import { computed } from 'vue';

import type {
    HardwareSnapshotResponse,
    OutputCapability,
    OutputDefinition,
} from '@src/api/generated-client';
import ActionGroup from '@src/components/ActionGroup.vue';
import DraftBadge from '@src/components/DraftBadge.vue';

import {
    buildOutputConfigDefaults,
    getOutputAvailability,
    getOutputCapability,
} from '../../composables/useOutputs';

type OutputEditorMode = 'create' | 'edit' | null;

interface SchemaFieldOption
{
    label: string;
    value: string;
}

interface SchemaField
{
    id: string;
    label: string;
    description: string;
    control: 'text' | 'number' | 'select' | 'checkbox' | 'textarea';
    required: boolean;
    minimum?: number;
    maximum?: number;
    options: Array<SchemaFieldOption>;
}

function isRecord(value: unknown): value is Record<string, unknown>
{
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function readSchemaProperties(schema: Record<string, unknown> | undefined)
{
    if (!schema || !isRecord(schema.properties))
    {
        return {};
    }

    const configProperty = schema.properties.config;
    if (isRecord(configProperty) && isRecord(configProperty.properties))
    {
        return configProperty.properties;
    }

    return Object.fromEntries(Object.entries(schema.properties).filter(([key, property]) => {
        if (key === 'id' || key === 'tp' || key === 'len' || key === 'title' || key === 'type' || key === 'length')
        {
            return false;
        }

        return !isRecord(property) || property.const === undefined;
    }));
}

function createSchemaField(id: string, schema: unknown, requiredFields: ReadonlyArray<string>): SchemaField
{
    const fieldSchema = isRecord(schema) ? schema : {};
    const options = Array.isArray(fieldSchema.enum)
        ? fieldSchema.enum.map((value) => ({
            label: String(value),
            value: String(value),
        }))
        : [];

    let control: SchemaField['control'] = 'text';
    if (options.length > 0)
    {
        control = 'select';
    }
    else if (fieldSchema.type === 'boolean')
    {
        control = 'checkbox';
    }
    else if (fieldSchema.type === 'integer' || fieldSchema.type === 'number')
    {
        control = 'number';
    }
    else if (fieldSchema.type === 'object' || fieldSchema.type === 'array')
    {
        control = 'textarea';
    }

    return {
        id,
        label: typeof fieldSchema.title === 'string' ? fieldSchema.title : id,
        description: typeof fieldSchema.description === 'string' ? fieldSchema.description : '',
        control,
        required: requiredFields.includes(id),
        minimum: typeof fieldSchema.minimum === 'number' ? fieldSchema.minimum : undefined,
        maximum: typeof fieldSchema.maximum === 'number' ? fieldSchema.maximum : undefined,
        options,
    };
}

const props = defineProps<{
    draft: OutputDefinition;
    mode: OutputEditorMode;
    capabilities: ReadonlyArray<OutputCapability>;
    hardware: HardwareSnapshotResponse | null;
}>();

const emit = defineEmits<{
    patch: [patch: Partial<OutputDefinition>];
    save: [];
    delete: [];
    discard: [];
}>();

const selectedCapability = computed(() => getOutputCapability(props.capabilities, props.draft.type));
const availability = computed(() => getOutputAvailability(selectedCapability.value, props.hardware));
const schemaFields = computed(() => {
    const capability = selectedCapability.value;
    if (!capability || !isRecord(capability.configSchema))
    {
        return [] as Array<SchemaField>;
    }

    const properties = readSchemaProperties(capability.configSchema);
    const requiredFields = Array.isArray(capability.configSchema.required)
        ? capability.configSchema.required.filter((value): value is string => typeof value === 'string')
        : [];

    return Object.entries(properties).map(([id, schema]) => createSchemaField(id, schema, requiredFields));
});

const isValid = computed(() => Boolean(props.draft.outputKey.trim()) && Boolean(props.draft.title.trim()) && Boolean(props.draft.type.trim()) && Number(props.draft.length) > 0);

function patchConfigField(id: string, value: unknown)
{
    emit('patch', {
        config: {
            ...props.draft.config,
            [id]: value,
        },
    });
}

function readFieldValue(id: string)
{
    return props.draft.config?.[id];
}

function handleTypeChange(event: Event)
{
    const nextType = (event.target as HTMLSelectElement).value;
    const nextCapability = getOutputCapability(props.capabilities, nextType);

    emit('patch', {
        type: nextType,
        config: buildOutputConfigDefaults(nextCapability),
    });
}
</script>

<template>
  <section class="output-editor">
    <header class="output-editor-header">
      <div class="output-editor-heading">
        <p class="output-editor-kicker">Output editor</p>
        <h2>{{ mode === 'create' ? 'Create output' : draft.title || draft.outputKey }}</h2>
      </div>

      <div class="output-editor-status">
        <DraftBadge :mode="mode" />
        <span class="availability-chip" :data-tone="availability.tone">{{ availability.label }}</span>
      </div>
    </header>

    <p class="output-editor-summary">{{ availability.summary }}</p>

    <div class="output-editor-fields">
      <label class="output-field">
        <span>Title</span>
        <input :value="draft.title" type="text" @input="emit('patch', { title: ($event.target as HTMLInputElement).value })">
      </label>

      <label class="output-field">
        <span>Key</span>
        <input :value="draft.outputKey" type="text" :readonly="mode === 'edit'" @input="emit('patch', { outputKey: ($event.target as HTMLInputElement).value })">
      </label>

      <label class="output-field">
        <span>Type</span>
        <select :value="draft.type" @change="handleTypeChange">
          <option v-for="capability in capabilities" :key="capability.type" :value="capability.type">
            {{ capability.type }}
          </option>
        </select>
      </label>

      <label class="output-field">
        <span>Length</span>
        <input
          :value="draft.length"
          type="number"
          min="1"
          step="1"
          @input="emit('patch', { length: Math.max(1, Number(($event.target as HTMLInputElement).value || 1)) })"
        >
      </label>

      <label v-for="field in schemaFields" :key="field.id" class="output-field" :data-control="field.control">
        <span>{{ field.label }}</span>

        <select
          v-if="field.control === 'select'"
          :value="String(readFieldValue(field.id) ?? '')"
          @change="patchConfigField(field.id, ($event.target as HTMLSelectElement).value)"
        >
          <option v-for="option in field.options" :key="option.value" :value="option.value">{{ option.label }}</option>
        </select>

        <input
          v-else-if="field.control === 'number'"
          :value="Number(readFieldValue(field.id) ?? field.minimum ?? 0)"
          type="number"
          :min="field.minimum"
          :max="field.maximum"
          @input="patchConfigField(field.id, Number(($event.target as HTMLInputElement).value || 0))"
        >

        <textarea
          v-else-if="field.control === 'textarea'"
          rows="4"
          :value="String(readFieldValue(field.id) ?? '')"
          @input="patchConfigField(field.id, ($event.target as HTMLTextAreaElement).value)"
        />

        <input
          v-else-if="field.control === 'checkbox'"
          :checked="Boolean(readFieldValue(field.id))"
          type="checkbox"
          @change="patchConfigField(field.id, ($event.target as HTMLInputElement).checked)"
        >

        <input
          v-else
          :value="String(readFieldValue(field.id) ?? '')"
          type="text"
          @input="patchConfigField(field.id, ($event.target as HTMLInputElement).value)"
        >

        <small v-if="field.description">{{ field.description }}</small>
      </label>
    </div>

    <ActionGroup>
      <button type="button" class="editor-action editor-action-primary" :disabled="!isValid" @click="emit('save')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M3 12.5h10" />
            <path d="M4 3.5h6.5L13 6v6.5H4z" />
            <path d="M6 3.5v3h4v-3" />
          </svg>
        </span>
        <span>Save</span>
      </button>
      <button type="button" class="editor-action" @click="emit('discard')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M13 8A5 5 0 1 1 8 3" />
            <path d="M8 1.75v2.5h2.5" />
          </svg>
        </span>
        <span>Reset</span>
      </button>
      <button v-if="mode === 'edit'" type="button" class="editor-action editor-action-danger" @click="emit('delete')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M3.5 4.5h9" />
            <path d="M6 2.75h4" />
            <path d="M5 4.5v8h6v-8" />
            <path d="M6.75 6.5v4" />
            <path d="M9.25 6.5v4" />
          </svg>
        </span>
        <span>Delete</span>
      </button>
    </ActionGroup>
  </section>
</template>

<style scoped>
.output-editor {
  display: grid;
  gap: 16px;
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.output-editor-header {
  display: flex;
  flex-wrap: wrap;
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.output-editor-heading,
.output-editor-status,
.output-editor-fields {
  display: grid;
  gap: 10px;
}

.output-editor-kicker,
.output-editor-heading h2,
.output-editor-summary,
.output-field span,
.output-field small {
  margin: 0;
}

.output-editor-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.output-editor-status {
  justify-items: end;
}

.output-editor-summary,
.output-field small {
  color: var(--muted);
  line-height: 1.5;
}

.button-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 18px;
  height: 18px;
}

.button-icon svg {
  width: 18px;
  height: 18px;
  fill: none;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.6;
}

.output-editor-fields {
  grid-template-columns: repeat(2, minmax(0, 1fr));
}

.output-field {
  display: grid;
  gap: 8px;
}

.output-field[data-control='textarea'] {
  grid-column: 1 / -1;
}

.output-field input,
.output-field select,
.output-field textarea,
.editor-action {
  min-height: 40px;
  padding: 0 12px;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: rgba(15 18 24 / 0.72);
  color: var(--ink);
}

.editor-action {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 10px;
}

.output-field input[type='checkbox'] {
  min-height: 20px;
  width: 20px;
  padding: 0;
}

.output-field textarea {
  min-height: 96px;
  padding: 10px 12px;
  resize: vertical;
}

.editor-action {
  font-weight: 700;
}

.editor-action-primary {
  border-color: color-mix(in srgb, var(--accent) 44%, transparent);
  background: color-mix(in srgb, var(--accent) 20%, rgba(255 255 255 / 0.06));
}

.editor-action-danger {
  border-color: color-mix(in srgb, var(--danger) 40%, transparent);
  color: color-mix(in srgb, var(--danger) 78%, white);
}

.editor-action:disabled {
  opacity: 0.55;
}

.availability-chip {
  display: inline-flex;
  align-items: center;
  min-height: 28px;
  padding: 0 10px;
  border-radius: 999px;
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.06em;
  text-transform: uppercase;
}

.availability-chip[data-tone='success'] {
  background: color-mix(in srgb, var(--success) 30%, rgba(255 255 255 / 0.08));
  color: #08130c;
}

.availability-chip[data-tone='warning'] {
  background: color-mix(in srgb, var(--warm) 34%, rgba(255 255 255 / 0.08));
  color: #221603;
}

.availability-chip[data-tone='loading'] {
  background: rgba(255 255 255 / 0.12);
  color: var(--ink);
}

@media (max-width: 720px) {
  .output-editor-fields {
    grid-template-columns: minmax(0, 1fr);
  }
}
</style>