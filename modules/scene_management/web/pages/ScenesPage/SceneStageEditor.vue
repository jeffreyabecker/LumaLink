<script setup lang="ts">
import type {
    EffectCatalogEntry,
    EffectParameterDescriptor,
    ScalarValue,
    SceneAbstractParameterDescriptor,
    SceneStageParameterValue,
    SceneStageRecord,
} from '../../composables/useScenes';

import { getSceneBindingMode, isSceneExpressionValue, isSceneReferenceValue, type SceneBindingMode } from '../../composables/useScenes';

const props = defineProps<{
    stages: ReadonlyArray<SceneStageRecord>;
    effectCatalog: ReadonlyArray<EffectCatalogEntry>;
    abstractParameters: ReadonlyArray<SceneAbstractParameterDescriptor>;
}>();

const emit = defineEmits<{
    update: [stages: Array<SceneStageRecord>];
}>();

function cloneScalarValue<TValue extends ScalarValue>(value: TValue): TValue
{
    if (Array.isArray(value))
    {
    return value.map((entry) => cloneScalarValue(entry as ScalarValue)) as unknown as TValue;
    }

    if (value !== null && typeof value === 'object')
    {
    return { ...(value as Record<string, unknown>) } as unknown as TValue;
    }

    return value;
}

function cloneStageParameterValue(value: SceneStageParameterValue): SceneStageParameterValue
{
    if (isSceneExpressionValue(value))
    {
        return { expr: value.expr };
    }

    if (isSceneReferenceValue(value))
    {
        return { ref: value.ref };
    }

    return cloneScalarValue(value);
}

function cloneStage(stage: SceneStageRecord): SceneStageRecord
{
    return {
        stageIndex: stage.stageIndex,
        effectId: stage.effectId,
        parameters: Object.fromEntries(
            Object.entries(stage.parameters ?? {}).map(([key, value]) => [key, cloneStageParameterValue(value)]),
        ),
    };
}

function findEffect(effectId: string)
{
    return props.effectCatalog.find((effect) => effect.id === effectId) ?? null;
}

function numericAbstractParameters()
{
    return props.abstractParameters.filter((parameter) => parameter.type !== 'Lookup');
}

function lookupAbstractParameters()
{
    return props.abstractParameters.filter((parameter) => parameter.type === 'Lookup');
}

function createStage(effectId?: string): SceneStageRecord
{
    const effect = findEffect(effectId ?? props.effectCatalog[0]?.id ?? '') ?? props.effectCatalog[0] ?? null;
    return {
        stageIndex: props.stages.length,
        effectId: effect?.id ?? '',
        parameters: Object.fromEntries((effect?.parameters ?? []).map((parameter) => [parameter.id, cloneScalarValue(parameter.initialValue)])),
    };
}

function patchStages(nextStages: Array<SceneStageRecord>)
{
    emit('update', nextStages.map((stage, stageIndex) => ({
        ...cloneStage(stage),
        stageIndex,
    })));
}

function patchStage(index: number, patch: Partial<SceneStageRecord>)
{
    patchStages(props.stages.map((stage, stageIndex) => stageIndex === index
        ? {
            ...cloneStage(stage),
            ...patch,
            parameters: patch.parameters
                ? Object.fromEntries(Object.entries(patch.parameters).map(([key, value]) => [key, cloneStageParameterValue(value)]))
                : Object.fromEntries(Object.entries(stage.parameters ?? {}).map(([key, value]) => [key, cloneStageParameterValue(value)])),
        }
        : cloneStage(stage)));
}

function addStage()
{
    patchStages([...props.stages.map(cloneStage), createStage()]);
}

function removeStage(index: number)
{
    patchStages(props.stages.filter((_, stageIndex) => stageIndex !== index).map(cloneStage));
}

function handleEffectChange(index: number, effectId: string)
{
    const effect = findEffect(effectId);
    patchStage(index, {
        effectId,
        parameters: Object.fromEntries((effect?.parameters ?? []).map((parameter) => [parameter.id, cloneScalarValue(parameter.initialValue)])),
    });
}

function setBindingMode(index: number, descriptor: EffectParameterDescriptor, mode: SceneBindingMode)
{
    const currentStage = props.stages[index];
    if (!currentStage)
    {
        return;
    }

    const nextParameters = Object.fromEntries(
        Object.entries(currentStage.parameters ?? {}).map(([key, value]) => [key, cloneStageParameterValue(value)]),
    );

    if (mode === 'expression')
    {
        nextParameters[descriptor.id] = { expr: numericAbstractParameters()[0]?.id ?? '' };
    }
    else if (mode === 'reference')
    {
        nextParameters[descriptor.id] = { ref: lookupAbstractParameters()[0]?.id ?? '' };
    }
    else
    {
        nextParameters[descriptor.id] = cloneScalarValue(descriptor.initialValue);
    }

    patchStage(index, { parameters: nextParameters });
}

function patchBinding(index: number, parameterId: string, value: SceneStageParameterValue)
{
    const currentStage = props.stages[index];
    if (!currentStage)
    {
        return;
    }

    patchStage(index, {
        parameters: {
            ...Object.fromEntries(Object.entries(currentStage.parameters ?? {}).map(([key, entry]) => [key, cloneStageParameterValue(entry)])),
            [parameterId]: cloneStageParameterValue(value),
        },
    });
}

function literalValue(binding: SceneStageParameterValue | undefined)
{
    if (binding === undefined || isSceneExpressionValue(binding) || isSceneReferenceValue(binding))
    {
        return '';
    }

    return binding;
}

function expressionValue(binding: SceneStageParameterValue | undefined)
{
  return binding !== undefined && isSceneExpressionValue(binding) ? binding.expr : '';
}

function referenceValue(binding: SceneStageParameterValue | undefined)
{
  return binding !== undefined && isSceneReferenceValue(binding) ? binding.ref : '';
}

function descriptorInputKind(descriptor: EffectParameterDescriptor)
{
    if (descriptor.options.length > 0)
    {
        return 'select';
    }

    if (typeof descriptor.initialValue === 'boolean')
    {
        return 'boolean';
    }

    if (typeof descriptor.initialValue === 'number')
    {
        return 'number';
    }

    return 'text';
}
</script>

<template>
  <section class="scene-stage-editor">
    <div class="section-header">
      <div>
        <p class="section-kicker">Effect stack</p>
        <h3>Stages</h3>
      </div>

      <button type="button" class="section-add" @click="addStage">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M8 3.25v9.5M3.25 8h9.5" />
          </svg>
        </span>
        <span>Add stage</span>
      </button>
    </div>

    <div v-for="(stage, stageIndex) in stages" :key="`stage-${stageIndex}`" class="stage-card">
      <div class="stage-card-header">
        <strong>Stage {{ stageIndex + 1 }}</strong>

        <button type="button" class="card-remove" :disabled="stages.length <= 1" @click="removeStage(stageIndex)">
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

      <label class="field">
        <span>Effect</span>
        <select :value="stage.effectId" @change="handleEffectChange(stageIndex, ($event.target as HTMLSelectElement).value)">
          <option value="">Select an effect</option>
          <option v-for="effect in effectCatalog" :key="effect.id" :value="effect.id">{{ effect.displayName }}</option>
        </select>
      </label>

      <p v-if="findEffect(stage.effectId)?.description" class="stage-description">{{ findEffect(stage.effectId)?.description }}</p>

      <div v-if="findEffect(stage.effectId)" class="stage-parameters">
        <div v-for="descriptor in findEffect(stage.effectId)?.parameters ?? []" :key="descriptor.id" class="binding-card">
          <div class="binding-card-header">
            <div>
              <strong>{{ descriptor.displayName }}</strong>
              <p>{{ descriptor.id }} · {{ descriptor.valueType }}</p>
            </div>

            <label class="field compact-field binding-mode-field">
              <span>Source</span>
              <select :value="getSceneBindingMode(stage.parameters?.[descriptor.id])" @change="setBindingMode(stageIndex, descriptor, ($event.target as HTMLSelectElement).value as SceneBindingMode)">
                <option value="literal">Literal</option>
                <option value="expression">Expression</option>
                <option value="reference">Reference</option>
              </select>
            </label>
          </div>

          <div v-if="getSceneBindingMode(stage.parameters?.[descriptor.id]) === 'literal'" class="binding-inputs">
            <label v-if="descriptorInputKind(descriptor) === 'select'" class="field">
              <span>Value</span>
              <select :value="String(literalValue(stage.parameters?.[descriptor.id]))" @change="patchBinding(stageIndex, descriptor.id, ($event.target as HTMLSelectElement).value)">
                <option v-for="option in descriptor.options" :key="option.id" :value="option.id">{{ option.displayName }}</option>
              </select>
            </label>

            <label v-else-if="descriptorInputKind(descriptor) === 'boolean'" class="field field-checkbox compact-field">
              <span>Enabled</span>
              <input :checked="Boolean(literalValue(stage.parameters?.[descriptor.id]))" type="checkbox" @change="patchBinding(stageIndex, descriptor.id, ($event.target as HTMLInputElement).checked)">
            </label>

            <label v-else-if="descriptorInputKind(descriptor) === 'number'" class="field">
              <span>Value</span>
              <input :value="Number(literalValue(stage.parameters?.[descriptor.id]) ?? 0)" type="number" @input="patchBinding(stageIndex, descriptor.id, Number(($event.target as HTMLInputElement).value || 0))">
            </label>

            <label v-else class="field">
              <span>Value</span>
              <input :value="String(literalValue(stage.parameters?.[descriptor.id]) ?? '')" type="text" @input="patchBinding(stageIndex, descriptor.id, ($event.target as HTMLInputElement).value)">
            </label>
          </div>

          <div v-else-if="getSceneBindingMode(stage.parameters?.[descriptor.id]) === 'expression'" class="binding-inputs">
            <label class="field">
              <span>Expression</span>
              <input :value="expressionValue(stage.parameters?.[descriptor.id])" type="text" @input="patchBinding(stageIndex, descriptor.id, { expr: ($event.target as HTMLInputElement).value })">
            </label>
            <p class="binding-hint">Use Slider, Toggle, or Select abstract parameter ids in arithmetic expressions.</p>
          </div>

          <div v-else class="binding-inputs">
            <label class="field">
              <span>Lookup parameter</span>
              <select :value="referenceValue(stage.parameters?.[descriptor.id])" @change="patchBinding(stageIndex, descriptor.id, { ref: ($event.target as HTMLSelectElement).value })">
                <option value="">Select a lookup parameter</option>
                <option v-for="parameter in lookupAbstractParameters()" :key="parameter.id" :value="parameter.id">{{ parameter.displayName || parameter.id }}</option>
              </select>
            </label>
            <p class="binding-hint">Reference mode substitutes the selected lookup choice value directly.</p>
          </div>
        </div>
      </div>

      <p v-else class="scene-empty-copy">Select an effect to define this stage.</p>
    </div>
  </section>
</template>

<style scoped>
.scene-stage-editor,
.stage-card,
.field,
.stage-parameters,
.binding-card,
.binding-inputs {
  display: grid;
  gap: 12px;
}

.section-header,
.stage-card-header,
.binding-card-header,
.section-add,
.card-remove {
  display: flex;
}

.section-header,
.stage-card-header,
.binding-card-header {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.section-kicker,
.section-header h3,
.field span,
.stage-description,
.binding-card-header p,
.binding-hint,
.scene-empty-copy {
  margin: 0;
}

.section-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.stage-card {
  padding: 16px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.binding-card {
  padding: 12px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 14px;
  background: rgba(255 255 255 / 0.02);
}

.binding-card-header p,
.binding-hint,
.stage-description,
.scene-empty-copy {
  color: var(--muted);
}

.binding-inputs {
  grid-template-columns: 1fr;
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

.compact-field {
  max-width: 240px;
}

.binding-mode-field {
  align-self: end;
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
  .binding-card-header {
    display: grid;
  }
}
</style>