<script setup lang="ts">
import { computed, ref } from 'vue';

import { schemaParameterCount } from '@src/types/jsonSchema';

import type { PaletteCatalogEntry } from '../../composables/usePalettes';

import type { PaletteVisibilityFilter } from '../../composables/usePalettes';
import { createBuiltinPaletteGradient, createPaletteGradient, parsePaletteStops } from '../../composables/usePalettes';

type PaletteListItem = {
  id: string;
  displayName: string;
  kind: 'saved' | 'animated';
  previewStyle: string;
  detail: string;
};

const props = defineProps<{
    savedPalettes: ReadonlyArray<PaletteCatalogEntry>;
    builtinPalettes: ReadonlyArray<PaletteCatalogEntry>;
    homepagePaletteIds: ReadonlyArray<string>;
    selectedKey: string | null;
    selectedFilters: ReadonlyArray<'saved' | 'animated'>;
    selectedVisibilityFilter: PaletteVisibilityFilter;
}>();

const emit = defineEmits<{
    select: [key: string];
    toggleFilter: [filter: 'saved' | 'animated'];
    setVisibilityFilter: [filter: PaletteVisibilityFilter];
    reorderHome: [key: string, toIndex: number];
    create: [];
}>();

const savedFilterEnabled = computed(() => props.selectedFilters.includes('saved'));
const animatedFilterEnabled = computed(() => props.selectedFilters.includes('animated'));
const visibilityFilterOptions = [
    { label: 'Curated', value: 'curated' },
    { label: 'Hidden', value: 'hidden' },
    { label: 'All', value: 'all' },
] as const;

function isCurated(id: string)
{
    return props.homepagePaletteIds.includes(id);
}

function comparePaletteNames(left: { id: string; displayName: string }, right: { id: string; displayName: string })
{
  return left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id);
}

function homepagePosition(id: string)
{
  const index = props.homepagePaletteIds.indexOf(id);
  return index >= 0 ? index : Number.MAX_SAFE_INTEGER;
}

function comparePaletteOrder(left: { id: string; displayName: string }, right: { id: string; displayName: string })
{
  const leftCurated = isCurated(left.id);
  const rightCurated = isCurated(right.id);

  if (leftCurated && rightCurated)
  {
    return homepagePosition(left.id) - homepagePosition(right.id) || comparePaletteNames(left, right);
  }

  if (leftCurated !== rightCurated)
  {
    return leftCurated ? -1 : 1;
  }

  return comparePaletteNames(left, right);
}

function matchesVisibilityFilter(id: string)
{
    if (props.selectedVisibilityFilter === 'all')
    {
        return true;
    }

    const curated = isCurated(id);
    return props.selectedVisibilityFilter === 'curated' ? curated : !curated;
}

const visiblePalettes = computed<PaletteListItem[]>(() => {
  const items: PaletteListItem[] = [];

  if (savedFilterEnabled.value)
  {
    items.push(...props.savedPalettes.map((palette) => ({
      id: palette.id,
      displayName: palette.displayName,
      kind: 'saved' as const,
      previewStyle: createPaletteGradient(parsePaletteStops(palette.stops ?? '')),
      detail: savedPaletteStopCount(palette),
    })));
  }

  if (animatedFilterEnabled.value)
  {
    items.push(...props.builtinPalettes.map((palette) => ({
      id: palette.id,
      displayName: palette.displayName,
      kind: 'animated' as const,
      previewStyle: createBuiltinPaletteGradient(palette.id),
      detail: builtinPaletteParameterCount(palette),
    })));
  }

  return items
    .filter((palette) => matchesVisibilityFilter(palette.id))
    .sort(comparePaletteOrder);
});
const anyVisiblePalettes = computed(() => visiblePalettes.value.length > 0);
const draggedHomepageId = ref<string | null>(null);

const emptyMessage = computed(() => {
    if (props.selectedVisibilityFilter === 'curated')
    {
        return 'No curated palettes match the current type filters.';
    }

    if (props.selectedVisibilityFilter === 'hidden')
    {
        return 'No hidden palettes match the current type filters.';
    }

    if (savedFilterEnabled.value && !animatedFilterEnabled.value)
    {
        return 'No saved palettes yet.';
    }

    if (!savedFilterEnabled.value && animatedFilterEnabled.value)
    {
        return 'No animated palettes are available.';
    }

    return 'No palettes match the current filters.';
});

function savedPaletteStopCount(palette: PaletteCatalogEntry)
{
  return `${parsePaletteStops(palette.stops ?? '').length} stops`;
}

function builtinPaletteParameterCount(palette: PaletteCatalogEntry)
{
  return `${schemaParameterCount(palette.parameters)} params`;
}

function handlePaletteDragStart(event: DragEvent, id: string)
{
    if (!isCurated(id))
    {
        return;
    }

    event.dataTransfer?.setData('text/plain', id);
    if (event.dataTransfer)
    {
        event.dataTransfer.effectAllowed = 'move';
    }

    draggedHomepageId.value = id;
}

function handlePaletteDrop(targetId: string)
{
    if (!draggedHomepageId.value || !isCurated(targetId))
    {
        return;
    }

    const targetIndex = props.homepagePaletteIds.indexOf(targetId);
    if (targetIndex >= 0)
    {
        emit('reorderHome', draggedHomepageId.value, targetIndex);
    }

    draggedHomepageId.value = null;
}

function handlePaletteDragEnd()
{
    draggedHomepageId.value = null;
}

function handleHandlePointerDown(event: PointerEvent)
{
    event.stopPropagation();
}
</script>

<template>
  <section class="palette-list">
    <header class="palette-list-header">
      <div>
        <p class="palette-list-kicker">Tools</p>
        <h2 class="palette-list-title">Palettes</h2>
      </div>

      <button type="button" class="palette-list-create" @click="emit('create')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M8 3.25v9.5M3.25 8h9.5" />
          </svg>
        </span>
        <span>Add Palette</span>
      </button>
    </header>

    <div class="palette-tabs" role="group" aria-label="Palette type filters">
      <button type="button" class="palette-tab" :data-active="savedFilterEnabled" @click="emit('toggleFilter', 'saved')">Saved</button>
      <button type="button" class="palette-tab" :data-active="animatedFilterEnabled" @click="emit('toggleFilter', 'animated')">Animated</button>
    </div>

    <div class="palette-visibility-tabs" role="group" aria-label="Palette visibility filters">
      <button
        v-for="option in visibilityFilterOptions"
        :key="option.value"
        type="button"
        class="palette-tab"
        :data-active="selectedVisibilityFilter === option.value"
        @click="emit('setVisibilityFilter', option.value)"
      >
        {{ option.label }}
      </button>
    </div>

    <p v-if="!anyVisiblePalettes" class="palette-list-empty">{{ emptyMessage }}</p>

    <div v-if="visiblePalettes.length > 0" class="palette-items">
      <button
        v-for="palette in visiblePalettes"
        :key="palette.id"
        type="button"
        class="palette-card"
        :data-selected="palette.id === selectedKey"
        :data-dragging="draggedHomepageId === palette.id"
        @click="emit('select', palette.id)"
        @dragover.prevent="isCurated(palette.id)"
        @drop.prevent="handlePaletteDrop(palette.id)"
      >
        <div class="palette-card-topline">
          <div class="palette-card-copy">
            <div class="palette-card-heading">
              <h3>{{ palette.displayName }}</h3>
              <span class="palette-kind">{{ palette.kind === 'saved' ? 'Saved' : 'Animated' }}</span>
              <span v-if="isCurated(palette.id)" class="palette-curated">Featured</span>
            </div>
            <p>{{ palette.id }}</p>
          </div>

          <div class="palette-home-order-meta">
            <span
              v-if="isCurated(palette.id)"
              class="palette-drag-handle"
              draggable="true"
              aria-label="Drag to reorder homepage palette"
              title="Drag to reorder homepage palette"
              @pointerdown="handleHandlePointerDown($event)"
              @dragstart.stop="handlePaletteDragStart($event, palette.id)"
              @dragend.stop="handlePaletteDragEnd"
            >
              <span class="button-icon" aria-hidden="true">
                <svg viewBox="0 0 16 16" focusable="false">
                  <path d="M5.25 3.5h.01M5.25 8h.01M5.25 12.5h.01M10.75 3.5h.01M10.75 8h.01M10.75 12.5h.01" />
                </svg>
              </span>
            </span>
            <span v-if="isCurated(palette.id)" class="palette-home-order-position">#{{ props.homepagePaletteIds.indexOf(palette.id) + 1 }}</span>
            <span class="palette-card-count">{{ palette.detail }}</span>
          </div>
        </div>

        <div class="palette-preview" :style="{ backgroundImage: palette.previewStyle }" />
      </button>
    </div>
  </section>
</template>

<style scoped>
.palette-list {
  display: grid;
  gap: 14px;
}

.palette-items {
  display: grid;
  gap: 10px;
}

.palette-list-header,
.palette-card-topline,
.palette-card-heading,
.palette-tabs,
.palette-visibility-tabs {
  display: flex;
}

.palette-list-header,
.palette-card-topline {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.palette-list-kicker,
.palette-list-title,
.palette-list-empty,
.palette-card h3,
.palette-card p {
  margin: 0;
}

.palette-list-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.palette-list-title {
  font-size: clamp(1.4rem, 2.3vw, 2rem);
}

.palette-tabs,
.palette-visibility-tabs {
  gap: 10px;
  flex-wrap: wrap;
}

.palette-tab,
.palette-list-create,
.palette-card {
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.04);
  color: var(--ink);
}

.palette-tab,
.palette-list-create {
  display: inline-flex;
  align-items: center;
  gap: 10px;
  min-height: 40px;
  padding: 0 16px;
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
  width: 18px;
  height: 18px;
  fill: none;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.6;
}

.palette-tab[data-active='true'] {
  border-color: color-mix(in srgb, var(--accent) 40%, transparent);
  background: color-mix(in srgb, var(--accent) 12%, rgba(255 255 255 / 0.04));
}

.palette-card {
  display: grid;
  gap: 12px;
  width: 100%;
  padding: 18px;
  text-align: left;
}

.palette-card[data-dragging='true'] {
  opacity: 0.55;
}

.palette-card[data-selected='true'] {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 12%, rgba(255 255 255 / 0.04));
}

.palette-card-copy {
  display: grid;
  gap: 4px;
}

.palette-home-order-meta {
  display: grid;
  justify-items: end;
  align-content: start;
  gap: 8px;
}

.palette-drag-handle {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 30px;
  min-width: 30px;
  height: 30px;
  padding: 0;
  margin-left: auto;
  border: 1px dashed color-mix(in srgb, var(--accent) 40%, var(--line));
  border-radius: 999px;
  background: rgba(255 255 255 / 0.04);
  color: var(--muted);
  cursor: grab;
}

.palette-drag-handle:active {
  cursor: grabbing;
}

.palette-card-heading {
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
}

.palette-card p,
.palette-list-empty,
.palette-card-count {
  color: var(--muted);
}

.palette-kind,
.palette-curated,
.palette-home-order-position,
.palette-card-count {
  display: inline-flex;
  align-items: center;
  min-height: 26px;
  padding: 0 10px;
  border-radius: 999px;
  font-size: 0.74rem;
  font-weight: 700;
  letter-spacing: 0.04em;
  text-transform: uppercase;
}

.palette-kind {
  background: rgba(255 255 255 / 0.08);
}

.palette-curated {
  background: color-mix(in srgb, var(--success) 30%, rgba(255 255 255 / 0.08));
  color: #09150d;
}

.palette-home-order-position {
  background: rgba(255 255 255 / 0.08);
}

.palette-preview {
  height: 22px;
  border-radius: 999px;
  border: 1px solid rgba(255 255 255 / 0.1);
}
</style>