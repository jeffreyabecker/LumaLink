<script setup lang="ts">
import { computed } from 'vue';

import type { OutputDefinition, SegmentRun } from '@src/api/generated-client';
import ActionGroup from '@src/components/ActionGroup.vue';
import DraftBadge from '@src/components/DraftBadge.vue';

import type { SegmentDraft } from '../../composables/useSegments';
import {
  describeSegmentRuns,
  getSegmentPixelCoverage,
  getSegmentRunBoundsError,
  getSegmentRunOverlapError,
} from '../../composables/useSegments';

const props = defineProps<{
    draft: SegmentDraft;
    mode: 'create' | 'edit' | null;
    outputs: ReadonlyArray<OutputDefinition>;
    active: boolean;
}>();

const emit = defineEmits<{
    patch: [patch: Partial<SegmentDraft>];
    toggleActive: [enabled: boolean];
    save: [];
    delete: [];
    discard: [];
}>();

const runSummary = computed(() => describeSegmentRuns(props.draft.runs));
const pixelCoverage = computed(() => getSegmentPixelCoverage(props.draft.runs));
const overlapError = computed(() => getSegmentRunOverlapError(props.draft.runs));
const boundsError = computed(() => getSegmentRunBoundsError(props.draft.runs, props.outputs));
const isValid = computed(() => {
    return Boolean(props.draft.segmentKey.trim())
        && Boolean(props.draft.title.trim())
        && props.draft.runs.some((run) => run.outputKey.trim() && Number(run.pixelLength) > 0)
    && !overlapError.value
    && !boundsError.value;
});

function getOutputLength(outputKey: string)
{
  return props.outputs.find((output) => output.outputKey === outputKey)?.length;
}

function patchRun(index: number, patch: Partial<SegmentRun>)
{
    const runs = props.draft.runs.map((run, runIndex) => runIndex === index
        ? {
            outputKey: patch.outputKey ?? run.outputKey,
            pixelStart: patch.pixelStart ?? run.pixelStart,
            pixelLength: patch.pixelLength ?? run.pixelLength,
        }
        : run);

    emit('patch', { runs });
}

function addRun()
{
    emit('patch', {
        runs: [
            ...props.draft.runs,
            {
                outputKey: props.outputs[0]?.outputKey ?? '',
                pixelStart: 0,
                pixelLength: 1,
            },
        ],
    });
}

function removeRun(index: number)
{
    emit('patch', {
        runs: props.draft.runs.filter((_, runIndex) => runIndex !== index),
    });
}
</script>

<template>
  <section class="segment-editor">
    <header class="segment-editor-header">
      <div class="segment-editor-heading">
        <p class="segment-editor-kicker">Segment editor</p>
        <h2>{{ mode === 'create' ? 'Create segment' : draft.title || draft.segmentKey }}</h2>
      </div>

      <DraftBadge :mode="mode" />
    </header>

    <p class="segment-editor-summary">{{ runSummary }}</p>
    <p class="segment-editor-summary">{{ pixelCoverage }} px total</p>

    <div class="segment-editor-fields">
      <label class="segment-field">
        <span>Title</span>
        <input :value="draft.title" type="text" @input="emit('patch', { title: ($event.target as HTMLInputElement).value })">
      </label>

      <label class="segment-field">
        <span>Key</span>
        <input :value="draft.segmentKey" type="text" :readonly="mode === 'edit'" @input="emit('patch', { segmentKey: ($event.target as HTMLInputElement).value })">
      </label>

      <label class="segment-field segment-field-checkbox">
        <span>Show on home</span>
        <input :checked="draft.curated" type="checkbox" @change="emit('patch', { curated: ($event.target as HTMLInputElement).checked })">
      </label>

      <label v-if="mode === 'edit'" class="segment-field segment-field-checkbox">
        <span>Enabled</span>
        <input :checked="active" type="checkbox" @change="emit('toggleActive', ($event.target as HTMLInputElement).checked)">
      </label>
    </div>

    <p v-if="overlapError || boundsError" class="segment-editor-error">{{ overlapError || boundsError }}</p>

    <section class="segment-runs">
      <header class="segment-runs-header">
        <h3>Runs</h3>
        <button type="button" class="segment-run-add" @click="addRun">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5M3.25 8h9.5" />
            </svg>
          </span>
          <span>Add Run</span>
        </button>
      </header>

      <article v-for="(run, index) in draft.runs" :key="index" class="segment-run-card">
        <label class="segment-field">
          <span>Output</span>
          <select :value="run.outputKey" @change="patchRun(index, { outputKey: ($event.target as HTMLSelectElement).value })">
            <option value="">Select output</option>
            <option v-for="output in outputs" :key="output.outputKey" :value="output.outputKey">{{ output.title || output.outputKey }}</option>
          </select>
        </label>

        <label class="segment-field">
          <span>Pixel start</span>
          <input :value="run.pixelStart" type="number" min="0" step="1" @input="patchRun(index, { pixelStart: Math.max(0, Number(($event.target as HTMLInputElement).value || 0)) })">
        </label>

        <label class="segment-field">
          <span>Pixel length</span>
          <input :value="run.pixelLength" type="number" min="1" step="1" @input="patchRun(index, { pixelLength: Math.max(1, Number(($event.target as HTMLInputElement).value || 1)) })">
        </label>

        <p v-if="getOutputLength(run.outputKey) !== undefined" class="segment-run-hint">
          Max span on {{ run.outputKey || 'selected output' }}: {{ getOutputLength(run.outputKey) }} px
        </p>

        <button type="button" class="segment-run-remove" :disabled="draft.runs.length <= 1" @click="removeRun(index)">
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
      </article>
    </section>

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
.segment-editor {
  display: grid;
  gap: 16px;
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.segment-editor-header,
.segment-runs-header {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}

.segment-editor-heading,
.segment-editor-fields,
.segment-runs,
.segment-run-card {
  display: grid;
  gap: 10px;
}

.segment-editor-kicker,
.segment-editor-heading h2,
.segment-editor-summary,
.segment-runs h3,
.segment-field span {
  margin: 0;
}

.segment-editor-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.segment-editor-summary {
  color: var(--muted);
  line-height: 1.5;
}

.segment-editor-error {
  margin: 0;
  color: color-mix(in srgb, var(--danger) 78%, white);
  font-weight: 600;
  line-height: 1.5;
}

.segment-run-hint {
  grid-column: 1 / -1;
  margin: 0;
  color: var(--muted);
  font-size: 0.85rem;
  line-height: 1.4;
}

.segment-editor-fields {
  grid-template-columns: repeat(2, minmax(0, 1fr));
}

.segment-field {
  display: grid;
  gap: 8px;
}

.segment-field-checkbox {
  align-content: end;
}

.segment-field input,
.segment-field select,
.segment-run-add,
.segment-run-remove,
.editor-action {
  min-height: 40px;
  padding: 0 12px;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: rgba(15 18 24 / 0.72);
  color: var(--ink);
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

.segment-field input[type='checkbox'] {
  min-height: 20px;
  width: 20px;
  padding: 0;
  margin: 0;
}

.segment-run-card {
  grid-template-columns: repeat(4, minmax(0, 1fr));
  padding: 14px;
  border: 1px solid var(--line);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.segment-run-add,
.segment-run-remove,
.editor-action {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 10px;
  font-weight: 700;
}

.segment-run-remove {
  align-self: end;
  justify-self: start;
  width: auto;
  min-width: 92px;
  min-height: 34px;
  padding: 0 10px;
  border-radius: 10px;
}

.segment-run-remove .button-icon {
  width: 14px;
  height: 14px;
}

.segment-run-remove .button-icon svg {
  width: 14px;
  height: 14px;
}

.editor-action-primary {
  border-color: color-mix(in srgb, var(--accent) 44%, transparent);
  background: color-mix(in srgb, var(--accent) 20%, rgba(255 255 255 / 0.06));
}

.editor-action-danger {
  border-color: color-mix(in srgb, var(--danger) 40%, transparent);
  color: color-mix(in srgb, var(--danger) 78%, white);
}

.editor-action:disabled,
.segment-run-remove:disabled {
  opacity: 0.55;
}

@media (max-width: 720px) {
  .segment-editor-fields,
  .segment-run-card {
    grid-template-columns: minmax(0, 1fr);
  }
}
</style>