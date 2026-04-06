<script setup lang="ts">
import { computed } from 'vue';

import type { PaletteCatalogEntry, StoppedPaletteRecord } from '@src/api/generated-client';

import { createBuiltinPaletteGradient, createPaletteGradient, parsePaletteStops } from '../../composables/usePalettes';

const props = defineProps<{
    savedPalettes: ReadonlyArray<StoppedPaletteRecord>;
    builtinPalettes: ReadonlyArray<PaletteCatalogEntry>;
    homepagePaletteIds: ReadonlyArray<string>;
    selectedKey: string | null;
  selectedFilters: ReadonlyArray<'saved' | 'animated'>;
}>();

const emit = defineEmits<{
  select: [key: string];
  toggleFilter: [filter: 'saved' | 'animated'];
    create: [];
}>();

const orderedSavedPalettes = computed(() => [...props.savedPalettes].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)));
const orderedBuiltinPalettes = computed(() => [...props.builtinPalettes].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)));
const savedFilterEnabled = computed(() => props.selectedFilters.includes('saved'));
const animatedFilterEnabled = computed(() => props.selectedFilters.includes('animated'));

function isCurated(id: string)
{
    return props.homepagePaletteIds.includes(id);
}

function savedPaletteStopCount(palette: StoppedPaletteRecord)
{
    return `${parsePaletteStops(palette.stops).length} stops`;
}

function builtinPaletteParameterCount(palette: PaletteCatalogEntry)
{
    return `${palette.parameters.length} params`;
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

    <div class="palette-tabs" role="group" aria-label="Palette filters">
      <button type="button" class="palette-tab" :data-active="savedFilterEnabled" @click="emit('toggleFilter', 'saved')">Saved</button>
      <button type="button" class="palette-tab" :data-active="animatedFilterEnabled" @click="emit('toggleFilter', 'animated')">Animated</button>
    </div>

    <p v-if="savedFilterEnabled && orderedSavedPalettes.length === 0" class="palette-list-empty">No saved palettes yet.</p>
    <p v-if="animatedFilterEnabled && orderedBuiltinPalettes.length === 0" class="palette-list-empty">No animated palettes are available.</p>

    <section v-if="savedFilterEnabled" class="palette-group">
      <header class="palette-group-header">
        <p class="palette-group-title">Saved</p>
      </header>

      <button
        v-for="palette in orderedSavedPalettes"
        :key="palette.id"
        type="button"
        class="palette-card"
        :data-selected="palette.id === selectedKey"
        @click="emit('select', palette.id)"
      >
        <div class="palette-card-topline">
          <div class="palette-card-copy">
            <div class="palette-card-heading">
              <h3>{{ palette.displayName }}</h3>
              <span class="palette-kind">Saved</span>
              <span v-if="isCurated(palette.id)" class="palette-curated">Featured</span>
            </div>
            <p>{{ palette.id }}</p>
          </div>

          <span class="palette-card-count">{{ savedPaletteStopCount(palette) }}</span>
        </div>

        <div class="palette-preview" :style="{ backgroundImage: createPaletteGradient(parsePaletteStops(palette.stops)) }" />
      </button>
    </section>

    <section v-if="animatedFilterEnabled" class="palette-group">
      <header class="palette-group-header">
        <p class="palette-group-title">Animated</p>
      </header>

      <button
        v-for="palette in orderedBuiltinPalettes"
        :key="palette.id"
        type="button"
        class="palette-card"
        :data-selected="palette.id === selectedKey"
        @click="emit('select', palette.id)"
      >
        <div class="palette-card-topline">
          <div class="palette-card-copy">
            <div class="palette-card-heading">
              <h3>{{ palette.displayName }}</h3>
              <span class="palette-kind">Animated</span>
              <span v-if="isCurated(palette.id)" class="palette-curated">Featured</span>
            </div>
            <p>{{ palette.id }}</p>
          </div>

          <span class="palette-card-count">{{ builtinPaletteParameterCount(palette) }}</span>
        </div>

        <div class="palette-preview" :style="{ backgroundImage: createBuiltinPaletteGradient(palette.id) }" />
      </button>
    </section>
  </section>
</template>

<style scoped>
.palette-list {
  display: grid;
  gap: 14px;
}

.palette-group {
  display: grid;
  gap: 10px;
}

.palette-group-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.palette-group-title {
  margin: 0;
  color: var(--muted);
  font-size: 0.82rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.palette-list-header,
.palette-card-topline,
.palette-card-heading,
.palette-tabs {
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

.palette-tabs {
  gap: 10px;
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

.palette-card[data-selected='true'] {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 12%, rgba(255 255 255 / 0.04));
}

.palette-card-copy {
  display: grid;
  gap: 4px;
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

.palette-preview {
  height: 22px;
  border-radius: 999px;
  border: 1px solid rgba(255 255 255 / 0.1);
}
</style>