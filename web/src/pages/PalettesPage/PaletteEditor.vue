<script setup lang="ts">
import { computed, ref } from 'vue';

import ActionGroup from '@src/components/ActionGroup.vue';
import DraftBadge from '@src/components/DraftBadge.vue';

import type { PaletteDraft, PaletteStop } from '../../composables/usePalettes';
import { createPaletteGradient } from '../../composables/usePalettes';

const props = defineProps<{
    draft: PaletteDraft;
    mode: 'create' | 'edit' | null;
    homepagePosition: number;
    homepageCount: number;
}>();

const emit = defineEmits<{
    patch: [patch: Partial<PaletteDraft>];
    save: [];
    delete: [];
    discard: [];
    duplicate: [];
    moveHome: [direction: -1 | 1];
}>();

const previewGradient = computed(() => createPaletteGradient(props.draft.stops));
const draggedStopIndex = ref<number | null>(null);
const isValid = computed(() => {
    return Boolean(props.draft.displayName.trim()) && props.draft.stops.length > 0 && props.draft.stops.every((stop) => Number.isFinite(stop.index) && stop.index >= 0 && stop.index <= 255 && /^[0-9A-F]{6}$/i.test(stop.color));
});
const canMoveHomeEarlier = computed(() => props.draft.curated && props.homepagePosition > 0);
const canMoveHomeLater = computed(() => props.draft.curated && props.homepagePosition >= 0 && props.homepagePosition + 1 < props.homepageCount);

function moveStop(fromIndex: number, toIndex: number)
{
    if (fromIndex === toIndex || fromIndex < 0 || toIndex < 0 || fromIndex >= props.draft.stops.length || toIndex >= props.draft.stops.length)
    {
        return;
    }

    const nextStops = props.draft.stops.map((stop) => ({ ...stop }));
    const [movedStop] = nextStops.splice(fromIndex, 1);
    if (!movedStop)
    {
        return;
    }

    nextStops.splice(toIndex, 0, movedStop);
    emit('patch', { stops: nextStops });
}

function patchStop(index: number, patch: Partial<PaletteStop>)
{
    const nextStops = props.draft.stops.map((stop, stopIndex) => stopIndex === index ? { ...stop, ...patch } : { ...stop });
    emit('patch', { stops: nextStops });
}

function addStop()
{
    const nextStops = [...props.draft.stops.map((stop) => ({ ...stop })), { index: 255, color: 'FFFFFF' }];
    emit('patch', { stops: nextStops });
}

function removeStop(index: number)
{
    const nextStops = props.draft.stops.filter((_, stopIndex) => stopIndex !== index).map((stop) => ({ ...stop }));
    emit('patch', { stops: nextStops });
}

function handleDragStart(index: number)
{
    draggedStopIndex.value = index;
}

function handleDrop(index: number)
{
    if (draggedStopIndex.value === null)
    {
        return;
    }

    moveStop(draggedStopIndex.value, index);
    draggedStopIndex.value = null;
}

function handleDragEnd()
{
    draggedStopIndex.value = null;
}
</script>

<template>
  <section class="palette-editor">
    <header class="palette-editor-header">
      <div class="palette-editor-heading">
        <p class="palette-editor-kicker">Palette editor</p>
        <h2>{{ mode === 'create' ? 'Create palette' : draft.displayName || draft.id }}</h2>
      </div>

      <div class="palette-editor-status">
        <DraftBadge :mode="mode" />
      </div>
    </header>

    <label class="palette-field">
      <span>Display name</span>
      <input :value="draft.displayName" type="text" @input="emit('patch', { displayName: ($event.target as HTMLInputElement).value })">
    </label>

    <label class="palette-field palette-toggle">
      <span>Available on home</span>
      <input :checked="draft.curated" type="checkbox" @change="emit('patch', { curated: ($event.target as HTMLInputElement).checked })">
    </label>

    <div class="palette-preview-block">
      <p class="palette-preview-label">Preview</p>
      <div class="palette-preview" :style="{ backgroundImage: previewGradient }" />
    </div>

    <div v-if="draft.curated" class="palette-home-order">
      <div class="palette-home-order-copy">
        <p class="palette-home-order-kicker">Home screen order</p>
        <strong>Position {{ homepagePosition + 1 }} of {{ homepageCount }}</strong>
      </div>

      <ActionGroup>
        <button type="button" class="editor-action" :disabled="!canMoveHomeEarlier" @click="emit('moveHome', -1)">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5" />
              <path d="M4.75 6.5 8 3.25 11.25 6.5" />
            </svg>
          </span>
          <span>Move Earlier</span>
        </button>
        <button type="button" class="editor-action" :disabled="!canMoveHomeLater" @click="emit('moveHome', 1)">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5" />
              <path d="M4.75 9.5 8 12.75 11.25 9.5" />
            </svg>
          </span>
          <span>Move Later</span>
        </button>
      </ActionGroup>
    </div>

    <div class="palette-stops">
      <div class="palette-stops-header">
        <h3>Stops</h3>
        <button type="button" class="palette-stop-add" @click="addStop">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5M3.25 8h9.5" />
            </svg>
          </span>
          <span>Add stop</span>
        </button>
      </div>

      <div
        v-for="(stop, index) in draft.stops"
        :key="`${index}-${stop.index}-${stop.color}`"
        class="palette-stop-row"
        :data-dragging="draggedStopIndex === index"
        draggable="true"
        @dragstart="handleDragStart(index)"
        @dragover.prevent
        @drop.prevent="handleDrop(index)"
        @dragend="handleDragEnd"
      >
        <button type="button" class="palette-stop-handle" aria-label="Drag to reorder stop">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M5.25 3.5h.01M5.25 8h.01M5.25 12.5h.01M10.75 3.5h.01M10.75 8h.01M10.75 12.5h.01" />
            </svg>
          </span>
        </button>

        <label class="palette-field">
          <span>Index</span>
          <input :value="stop.index" type="number" min="0" max="255" step="1" @input="patchStop(index, { index: Math.max(0, Math.min(255, Number(($event.target as HTMLInputElement).value || 0))) })">
        </label>

        <label class="palette-field">
          <span>Color</span>
          <div class="palette-color-fields">
            <input :value="`#${stop.color}`" type="color" @input="patchStop(index, { color: ($event.target as HTMLInputElement).value.replace('#', '').toUpperCase() })">
            <input :value="stop.color" type="text" maxlength="6" @input="patchStop(index, { color: ($event.target as HTMLInputElement).value.replace(/[^0-9a-f]/gi, '').toUpperCase().slice(0, 6) })">
          </div>
        </label>

        <button type="button" class="palette-stop-remove" :disabled="draft.stops.length <= 1" @click="removeStop(index)">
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
      <button type="button" class="editor-action" @click="emit('duplicate')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <rect x="5.25" y="5.25" width="7.5" height="7.5" rx="1.2" />
            <path d="M3.25 10.75v-7.5A1.25 1.25 0 0 1 4.5 2h7.25" />
          </svg>
        </span>
        <span>Duplicate</span>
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
.palette-editor,
.palette-editor-heading,
.palette-editor-status,
.palette-stops,
.palette-field,
.palette-preview-block {
  display: grid;
  gap: 12px;
}

.palette-home-order {
  display: grid;
  gap: 12px;
  padding: 16px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.palette-home-order-copy {
  display: grid;
  gap: 4px;
}

.palette-home-order-kicker {
  margin: 0;
  color: var(--muted);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.palette-editor {
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.palette-editor-header,
.palette-stops-header,
.palette-stop-row,
.palette-color-fields,
.editor-action,
.palette-stop-add,
.palette-stop-remove,
.palette-stop-handle {
  display: flex;
}

.palette-editor-header,
.palette-stops-header {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.palette-editor-kicker,
.palette-editor-heading h2,
.palette-preview-label,
.palette-field span,
.palette-stops h3 {
  margin: 0;
}

.palette-editor-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.palette-field input[type='text'],
.palette-field input[type='number'],
.palette-stop-add,
.palette-stop-remove,
.editor-action {
  min-height: 38px;
}

.palette-field input[type='text'],
.palette-field input[type='number'] {
  width: 100%;
  padding: 0 12px;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
}

.palette-toggle {
  grid-template-columns: 1fr auto;
  align-items: center;
}

.palette-preview {
  height: 26px;
  border-radius: 999px;
  border: 1px solid rgba(255 255 255 / 0.1);
}

.palette-stop-row {
  align-items: end;
  gap: 10px;
  padding: 12px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.02);
}

.palette-stop-row[data-dragging='true'] {
  opacity: 0.7;
  border-color: color-mix(in srgb, var(--accent) 45%, var(--line));
}

.palette-stop-row .palette-field {
  flex: 1 1 0;
}

.palette-color-fields {
  gap: 8px;
}

.palette-color-fields input[type='color'] {
  width: 52px;
  min-width: 52px;
  padding: 0;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: transparent;
}

.palette-stop-add,
.palette-stop-remove,
.palette-stop-handle,
.editor-action {
  display: inline-flex;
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

.palette-stop-handle {
  min-width: 42px;
  cursor: grab;
  align-self: stretch;
  border-radius: 14px;
}

.palette-stop-handle:active {
  cursor: grabbing;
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

@media (max-width: 720px) {
  .palette-stop-row {
    flex-wrap: wrap;
  }

  .palette-stop-handle {
    min-height: 38px;
    align-self: auto;
  }
}

.editor-action-primary {
  background: color-mix(in srgb, var(--accent) 18%, rgba(255 255 255 / 0.05));
}

.editor-action-danger {
  color: #ffd2d2;
  border-color: color-mix(in srgb, #d95c5c 45%, var(--line));
}
</style>