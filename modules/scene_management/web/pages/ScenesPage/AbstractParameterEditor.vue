<script setup lang="ts">
import type { SceneAbstractParameterDescriptor, SceneBuiltInLookupDefinition, SceneLookupChoice } from '../../composables/useScenes';

const props = defineProps<{
    parameters: ReadonlyArray<SceneAbstractParameterDescriptor>;
    builtInLookups: ReadonlyArray<SceneBuiltInLookupDefinition>;
}>();

const emit = defineEmits<{
    update: [parameters: Array<SceneAbstractParameterDescriptor>];
}>();

function cloneChoice(choice: SceneLookupChoice): SceneLookupChoice
{
    return {
        displayName: choice.displayName,
        value: choice.value,
    };
}

function cloneParameter(parameter: SceneAbstractParameterDescriptor): SceneAbstractParameterDescriptor
{
    return {
        ...parameter,
        choices: parameter.choices?.map(cloneChoice),
    };
}

function createChoice(): SceneLookupChoice
{
    return {
        displayName: '',
        value: '',
    };
}

function createParameter(): SceneAbstractParameterDescriptor
{
    return {
        id: '',
        displayName: '',
        type: 'Slider',
        minValue: 0,
        maxValue: 255,
        defaultValue: 128,
        choices: [],
        defaultChoice: 0,
        unit: '',
        icon: '',
    };
}

function parseChoiceValue(value: string)
{
    const trimmed = value.trim();
    if (/^-?\d+(?:\.\d+)?$/.test(trimmed))
    {
        return Number(trimmed);
    }

    return trimmed;
}

function patchParameters(nextParameters: Array<SceneAbstractParameterDescriptor>)
{
    emit('update', nextParameters.map(cloneParameter));
}

function patchParameter(index: number, patch: Partial<SceneAbstractParameterDescriptor>)
{
    patchParameters(props.parameters.map((parameter, parameterIndex) => {
        if (parameterIndex !== index)
        {
            return cloneParameter(parameter);
        }

        return {
            ...cloneParameter(parameter),
            ...patch,
            choices: patch.choices ? patch.choices.map(cloneChoice) : (parameter.choices?.map(cloneChoice) ?? []),
        };
    }));
}

function addParameter()
{
    patchParameters([...props.parameters.map(cloneParameter), createParameter()]);
}

function removeParameter(index: number)
{
    patchParameters(props.parameters.filter((_, parameterIndex) => parameterIndex !== index).map(cloneParameter));
}

function handleTypeChange(index: number, type: SceneAbstractParameterDescriptor['type'])
{
    if (type === 'Slider')
    {
        patchParameter(index, {
            type,
            minValue: 0,
            maxValue: 255,
            defaultValue: 128,
            choices: [],
            defaultChoice: undefined,
            builtInType: undefined,
        });
        return;
    }

    if (type === 'Toggle')
    {
        patchParameter(index, {
            type,
            minValue: undefined,
            maxValue: undefined,
            defaultValue: 0,
            choices: [],
            defaultChoice: undefined,
            builtInType: undefined,
        });
        return;
    }

    patchParameter(index, {
        type,
        minValue: undefined,
        maxValue: undefined,
        defaultValue: undefined,
        choices: [createChoice()],
        defaultChoice: 0,
        builtInType: undefined,
    });
}

function addChoice(parameterIndex: number)
{
    const parameter = props.parameters[parameterIndex];
    patchParameter(parameterIndex, {
        choices: [...(parameter?.choices?.map(cloneChoice) ?? []), createChoice()],
    });
}

function removeChoice(parameterIndex: number, choiceIndex: number)
{
    const parameter = props.parameters[parameterIndex];
    patchParameter(parameterIndex, {
        choices: (parameter?.choices ?? []).filter((_, index) => index !== choiceIndex).map(cloneChoice),
    });
}

function patchChoice(parameterIndex: number, choiceIndex: number, patch: Partial<SceneLookupChoice>)
{
    const parameter = props.parameters[parameterIndex];
    patchParameter(parameterIndex, {
        choices: (parameter?.choices ?? []).map((choice, index) => index === choiceIndex ? { ...cloneChoice(choice), ...patch } : cloneChoice(choice)),
    });
}

function resolveChoiceSet(parameter: SceneAbstractParameterDescriptor)
{
    if (parameter.type === 'Lookup' && parameter.builtInType)
    {
        return props.builtInLookups.find((lookup) => lookup.builtInType === parameter.builtInType)?.choices ?? [];
    }

    return parameter.choices ?? [];
}
</script>

<template>
  <section class="scene-parameter-editor">
    <div class="section-header">
      <div>
        <p class="section-kicker">Scene controls</p>
        <h3>Abstract parameters</h3>
      </div>

      <button type="button" class="section-add" @click="addParameter">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M8 3.25v9.5M3.25 8h9.5" />
          </svg>
        </span>
        <span>Add parameter</span>
      </button>
    </div>

    <p v-if="parameters.length === 0" class="scene-empty-copy">No abstract parameters yet.</p>

    <div v-for="(parameter, parameterIndex) in parameters" :key="`parameter-${parameterIndex}-${parameter.id}`" class="parameter-card">
      <div class="parameter-card-header">
        <strong>{{ parameter.displayName || parameter.id || `Parameter ${parameterIndex + 1}` }}</strong>

        <button type="button" class="card-remove" @click="removeParameter(parameterIndex)">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M3.5 4.5h9" />
              <path d="M6 2.75h4" />
              <path d="M5 4.5v8h6v-8" />
              <path d="M6.75 6.5v4" />
              <path d="M9.25 6.5v4" />
            </svg>
          </span>
          <span>Remove</span>
        </button>
      </div>

      <div class="parameter-grid parameter-grid-top">
        <label class="field">
          <span>Key</span>
          <input :value="parameter.id" type="text" @input="patchParameter(parameterIndex, { id: ($event.target as HTMLInputElement).value })">
        </label>

        <label class="field">
          <span>Label</span>
          <input :value="parameter.displayName" type="text" @input="patchParameter(parameterIndex, { displayName: ($event.target as HTMLInputElement).value })">
        </label>

        <label class="field">
          <span>Type</span>
          <select :value="parameter.type" @change="handleTypeChange(parameterIndex, ($event.target as HTMLSelectElement).value as SceneAbstractParameterDescriptor['type'])">
            <option value="Slider">Slider</option>
            <option value="Toggle">Toggle</option>
            <option value="Select">Select</option>
            <option value="Lookup">Lookup</option>
          </select>
        </label>
      </div>

      <div v-if="parameter.type === 'Slider'" class="parameter-grid">
        <label class="field">
          <span>Min</span>
          <input :value="parameter.minValue ?? 0" type="number" @input="patchParameter(parameterIndex, { minValue: Number(($event.target as HTMLInputElement).value || 0) })">
        </label>
        <label class="field">
          <span>Max</span>
          <input :value="parameter.maxValue ?? 255" type="number" @input="patchParameter(parameterIndex, { maxValue: Number(($event.target as HTMLInputElement).value || 0) })">
        </label>
        <label class="field">
          <span>Default</span>
          <input :value="parameter.defaultValue ?? 128" type="number" @input="patchParameter(parameterIndex, { defaultValue: Number(($event.target as HTMLInputElement).value || 0) })">
        </label>
        <label class="field">
          <span>Unit</span>
          <input :value="parameter.unit ?? ''" type="text" @input="patchParameter(parameterIndex, { unit: ($event.target as HTMLInputElement).value })">
        </label>
      </div>

      <div v-else-if="parameter.type === 'Toggle'" class="parameter-grid parameter-grid-toggle">
        <label class="field field-checkbox">
          <span>Default on</span>
          <input :checked="Boolean(parameter.defaultValue)" type="checkbox" @change="patchParameter(parameterIndex, { defaultValue: ($event.target as HTMLInputElement).checked ? 1 : 0 })">
        </label>
        <label class="field">
          <span>Icon hint</span>
          <input :value="parameter.icon ?? ''" type="text" @input="patchParameter(parameterIndex, { icon: ($event.target as HTMLInputElement).value })">
        </label>
      </div>

      <div v-else class="parameter-choices-block">
        <div v-if="parameter.type === 'Lookup'" class="parameter-grid">
          <label class="field">
            <span>Lookup source</span>
            <select :value="parameter.builtInType ?? ''" @change="patchParameter(parameterIndex, { builtInType: ($event.target as HTMLSelectElement).value || undefined })">
              <option value="">Custom choices</option>
              <option v-for="lookup in builtInLookups" :key="lookup.builtInType" :value="lookup.builtInType">{{ lookup.builtInType }}</option>
            </select>
          </label>
        </div>

        <div v-if="parameter.type === 'Select' || !parameter.builtInType" class="choices-editor">
          <div class="choices-header">
            <strong>Choices</strong>
            <button type="button" class="section-add compact" @click="addChoice(parameterIndex)">
              <span class="button-icon" aria-hidden="true">
                <svg viewBox="0 0 16 16" focusable="false">
                  <path d="M8 3.25v9.5M3.25 8h9.5" />
                </svg>
              </span>
              <span>Add choice</span>
            </button>
          </div>

          <div v-for="(choice, choiceIndex) in parameter.choices ?? []" :key="`choice-${choiceIndex}`" class="choice-row">
            <label class="field">
              <span>Label</span>
              <input :value="choice.displayName" type="text" @input="patchChoice(parameterIndex, choiceIndex, { displayName: ($event.target as HTMLInputElement).value })">
            </label>
            <label class="field">
              <span>Value</span>
              <input :value="String(choice.value ?? '')" type="text" @input="patchChoice(parameterIndex, choiceIndex, { value: parseChoiceValue(($event.target as HTMLInputElement).value) })">
            </label>
            <button type="button" class="card-remove compact" @click="removeChoice(parameterIndex, choiceIndex)">
              <span class="button-icon" aria-hidden="true">
                <svg viewBox="0 0 16 16" focusable="false">
                  <path d="M3.5 4.5h9" />
                  <path d="M6 2.75h4" />
                  <path d="M5 4.5v8h6v-8" />
                  <path d="M6.75 6.5v4" />
                  <path d="M9.25 6.5v4" />
                </svg>
              </span>
              <span>Remove</span>
            </button>
          </div>
        </div>

        <label class="field">
          <span>Default choice</span>
          <select :value="parameter.defaultChoice ?? 0" @change="patchParameter(parameterIndex, { defaultChoice: Number(($event.target as HTMLSelectElement).value || 0) })">
            <option v-for="(choice, choiceIndex) in resolveChoiceSet(parameter)" :key="`choice-default-${choiceIndex}`" :value="choiceIndex">{{ choice.displayName }}</option>
          </select>
        </label>
      </div>
    </div>
  </section>
</template>

<style scoped>
.scene-parameter-editor,
.parameter-card,
.field,
.choices-editor {
  display: grid;
  gap: 12px;
}

.section-header,
.parameter-card-header,
.choices-header,
.section-add,
.card-remove {
  display: flex;
}

.section-header,
.parameter-card-header,
.choices-header {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.section-kicker,
.section-header h3,
.scene-empty-copy,
.field span {
  margin: 0;
}

.section-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.scene-empty-copy {
  color: var(--muted);
}

.parameter-card {
  padding: 16px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.parameter-grid,
.choice-row {
  display: grid;
  gap: 10px;
}

.parameter-grid {
  grid-template-columns: repeat(auto-fit, minmax(140px, 1fr));
}

.parameter-grid-top {
  grid-template-columns: repeat(auto-fit, minmax(180px, 1fr));
}

.parameter-grid-toggle {
  grid-template-columns: minmax(180px, 220px) minmax(180px, 1fr);
}

.choice-row {
  grid-template-columns: minmax(160px, 1fr) minmax(140px, 1fr) auto;
  align-items: end;
}

.field input,
.field select,
.section-add,
.card-remove {
  min-height: 38px;
}

.field input,
.field select {
  width: 100%;
  padding: 0 12px;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
}

.field-checkbox {
  grid-template-columns: 1fr auto;
  align-items: center;
}

.field-checkbox input {
  width: auto;
  min-height: auto;
}

.section-add,
.card-remove {
  align-items: center;
  justify-content: center;
  gap: 10px;
  padding: 0 14px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  font-weight: 700;
}

.compact {
  min-height: 34px;
  padding: 0 12px;
}

.button-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 18px;
  height: 18px;
}

.button-icon svg {
  width: 16px;
  height: 16px;
  fill: none;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.6;
}

@media (max-width: 720px) {
  .choice-row,
  .parameter-grid-toggle {
    grid-template-columns: 1fr;
  }
}
</style>