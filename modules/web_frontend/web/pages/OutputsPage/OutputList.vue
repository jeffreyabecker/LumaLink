<script setup lang="ts">
import { computed } from 'vue';

import type {
    HardwareSnapshotResponse,
    OutputCapability,
    OutputDefinition,
} from '@src/api/generated-client';

import { getOutputAvailability, getOutputCapability } from '../../composables/useOutputs';

const props = defineProps<{
    outputs: ReadonlyArray<OutputDefinition>;
    selectedKey: string | null;
    capabilities: ReadonlyArray<OutputCapability>;
    hardware: HardwareSnapshotResponse | null;
}>();

const emit = defineEmits<{
    select: [key: string];
    create: [];
}>();

const orderedOutputs = computed(() => [...props.outputs].sort((left, right) => left.title.localeCompare(right.title) || left.outputKey.localeCompare(right.outputKey)));

function getAvailability(output: OutputDefinition)
{
    return getOutputAvailability(getOutputCapability(props.capabilities, output.type), props.hardware);
}
</script>

<template>
  <section class="output-list">
    <header class="output-list-header">
      <div>
        <p class="output-list-kicker">Settings</p>
        <h2 class="output-list-title">Outputs</h2>
      </div>

      <button type="button" class="output-list-create" @click="emit('create')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M8 3.25v9.5M3.25 8h9.5" />
          </svg>
        </span>
        <span>Add Output</span>
      </button>
    </header>

    <p v-if="orderedOutputs.length === 0" class="output-list-empty">No outputs are configured yet.</p>

    <button
      v-for="output in orderedOutputs"
      :key="output.outputKey"
      type="button"
      class="output-card"
      :data-selected="output.outputKey === selectedKey"
      @click="emit('select', output.outputKey)"
    >
      <div class="output-card-topline">
        <div class="output-card-copy">
          <h3>{{ output.title || output.outputKey }}</h3>
          <p>{{ output.type }} · {{ output.length }} px</p>
        </div>

        <span class="availability-chip" :data-tone="getAvailability(output).tone">{{ getAvailability(output).label }}</span>
      </div>

      <p class="output-card-summary">{{ getAvailability(output).summary }}</p>
    </button>
  </section>
</template>

<style scoped>
.output-list {
  display: grid;
  gap: 14px;
}

.output-list-header {
  display: flex;
  flex-wrap: wrap;
  align-items: end;
  justify-content: space-between;
  gap: 12px;
}

.output-list-kicker,
.output-list-title,
.output-list-empty,
.output-card h3,
.output-card p {
  margin: 0;
}

.output-list-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.output-list-title {
  font-size: clamp(1.4rem, 2.3vw, 2rem);
}

.output-list-create,
.output-card {
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.04);
  color: var(--ink);
}

.output-list-create {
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

.output-card {
  display: grid;
  gap: 10px;
  width: 100%;
  padding: 18px;
  text-align: left;
  cursor: pointer;
}

.output-card[data-selected='true'] {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 12%, rgba(255 255 255 / 0.04));
}

.output-card-topline {
  display: flex;
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.output-card-copy {
  display: grid;
  gap: 4px;
}

.output-card-copy p,
.output-card-summary,
.output-list-empty {
  color: var(--muted);
  line-height: 1.5;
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
  white-space: nowrap;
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
</style>