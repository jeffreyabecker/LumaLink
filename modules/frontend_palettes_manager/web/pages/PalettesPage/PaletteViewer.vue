<script setup lang="ts">
import { computed } from 'vue';

import { inferSchemaControlKind, readSchemaProperties, readSchemaTitle } from '@src/types/jsonSchema';

import type { PaletteCatalogEntry } from '../../composables/usePalettes';

import ActionGroup from '@src/components/ActionGroup.vue';

import { createBuiltinPaletteGradient } from '../../composables/usePalettes';

const props = defineProps<{
    palette: PaletteCatalogEntry;
    curated: boolean;
  homepagePosition: number;
  homepageCount: number;
}>();

const emit = defineEmits<{
    duplicate: [];
    toggleCuration: [value: boolean];
  moveHome: [direction: -1 | 1];
}>();

const paletteParameters = computed(() =>
  Object.entries(readSchemaProperties(props.palette.parameters)).map(([id, schema]) => ({
    id,
    displayName: readSchemaTitle(schema, id),
    controlType: inferSchemaControlKind(schema),
  })),
);
</script>

<template>
  <section class="palette-viewer">
    <header class="palette-viewer-header">
      <div>
        <p class="palette-viewer-kicker">Built-in palette</p>
        <h2>{{ palette.displayName }}</h2>
        <p class="palette-viewer-id">{{ palette.id }}</p>
      </div>

      <label class="palette-viewer-toggle">
        <span>Available on home</span>
        <input :checked="curated" type="checkbox" @change="emit('toggleCuration', ($event.target as HTMLInputElement).checked)">
      </label>
    </header>

    <div class="palette-viewer-preview" :style="{ backgroundImage: createBuiltinPaletteGradient(palette.id) }" />

    <div v-if="curated" class="palette-home-order">
      <div class="palette-home-order-copy">
        <p class="palette-home-order-kicker">Home screen order</p>
        <strong>Position {{ homepagePosition + 1 }} of {{ homepageCount }}</strong>
      </div>

      <ActionGroup>
        <button type="button" class="viewer-action" :disabled="homepagePosition <= 0" @click="emit('moveHome', -1)">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5" />
              <path d="M4.75 6.5 8 3.25 11.25 6.5" />
            </svg>
          </span>
          <span>Move Earlier</span>
        </button>
        <button type="button" class="viewer-action" :disabled="homepagePosition + 1 >= homepageCount" @click="emit('moveHome', 1)">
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

    <div class="palette-parameters">
      <h3>Parameters</h3>
      <p v-if="paletteParameters.length === 0" class="palette-parameters-empty">This palette has no configurable parameters.</p>

      <div v-for="parameter in paletteParameters" :key="parameter.id" class="palette-parameter-card">
        <div class="palette-parameter-copy">
          <strong>{{ parameter.displayName }}</strong>
          <p>{{ parameter.id }} · {{ parameter.controlType }}</p>
        </div>
      </div>
    </div>

    <ActionGroup>
      <button type="button" class="viewer-action" @click="emit('duplicate')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <rect x="5.25" y="5.25" width="7.5" height="7.5" rx="1.2" />
            <path d="M3.25 10.75v-7.5A1.25 1.25 0 0 1 4.5 2h7.25" />
          </svg>
        </span>
        <span>Duplicate to saved palette</span>
      </button>
    </ActionGroup>
  </section>
</template>

<style scoped>
.palette-viewer,
.palette-parameters,
.palette-home-order {
  display: grid;
  gap: 16px;
}

.palette-home-order {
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

.palette-viewer {
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.palette-viewer-header,
.palette-viewer-toggle {
  display: flex;
}

.palette-viewer-header {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.palette-viewer-kicker,
.palette-viewer-header h2,
.palette-viewer-id,
.palette-parameters h3,
.palette-parameters-empty,
.palette-parameter-copy p {
  margin: 0;
}

.palette-viewer-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.palette-viewer-id,
.palette-parameters-empty,
.palette-parameter-copy p {
  color: var(--muted);
}

.palette-viewer-toggle {
  align-items: center;
  gap: 10px;
}

.palette-viewer-preview {
  height: 28px;
  border-radius: 999px;
  border: 1px solid rgba(255 255 255 / 0.1);
}

.palette-parameter-card {
  padding: 14px;
  border: 1px solid var(--line);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.palette-parameter-copy {
  display: grid;
  gap: 4px;
}

.viewer-action {
  display: inline-flex;
  align-items: center;
  gap: 10px;
  min-height: 38px;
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
  width: 18px;
  height: 18px;
  fill: none;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.6;
}
</style>