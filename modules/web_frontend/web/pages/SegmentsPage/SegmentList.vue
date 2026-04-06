<script setup lang="ts">
import { computed } from 'vue';

import type { SegmentsOverviewItem } from '@src/api/generated-client';

import { describeSegmentRuns, getSegmentPixelCoverage } from '../../composables/useSegments';

const props = defineProps<{
    segments: ReadonlyArray<SegmentsOverviewItem>;
    selectedKey: string | null;
}>();

const emit = defineEmits<{
    select: [key: string];
    create: [];
}>();

const orderedSegments = computed(() => [...props.segments].sort((left, right) => left.segment.title.localeCompare(right.segment.title) || left.segment.segmentKey.localeCompare(right.segment.segmentKey)));
</script>

<template>
  <section class="segment-list">
    <header class="segment-list-header">
      <div>
        <p class="segment-list-kicker">Settings</p>
        <h2 class="segment-list-title">Segments</h2>
      </div>

      <button type="button" class="segment-list-create" @click="emit('create')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M8 3.25v9.5M3.25 8h9.5" />
          </svg>
        </span>
        <span>Add Segment</span>
      </button>
    </header>

    <p v-if="orderedSegments.length === 0" class="segment-list-empty">No segments are configured yet.</p>

    <button
      v-for="item in orderedSegments"
      :key="item.segment.segmentKey"
      type="button"
      class="segment-card"
      :data-selected="item.segment.segmentKey === selectedKey"
      @click="emit('select', item.segment.segmentKey)"
    >
      <div class="segment-card-topline">
        <div class="segment-card-copy">
          <h3>{{ item.segment.title || item.segment.segmentKey }}</h3>
          <p>{{ item.segment.segmentKey }}</p>
        </div>
      </div>

      <p class="segment-card-summary">{{ describeSegmentRuns(item.segment.runs) }}</p>
      <p class="segment-card-metric">{{ getSegmentPixelCoverage(item.segment.runs) }} px total</p>
    </button>
  </section>
</template>

<style scoped>
.segment-list {
  display: grid;
  gap: 14px;
}

.segment-list-header {
  display: flex;
  flex-wrap: wrap;
  align-items: end;
  justify-content: space-between;
  gap: 12px;
}

.segment-list-kicker,
.segment-list-title,
.segment-list-empty,
.segment-card h3,
.segment-card p {
  margin: 0;
}

.segment-list-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.segment-list-title {
  font-size: clamp(1.4rem, 2.3vw, 2rem);
}

.segment-list-create,
.segment-card {
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.04);
  color: var(--ink);
}

.segment-list-create {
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

.segment-card {
  display: grid;
  gap: 10px;
  width: 100%;
  padding: 18px;
  text-align: left;
  cursor: pointer;
}

.segment-card[data-selected='true'] {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 12%, rgba(255 255 255 / 0.04));
}

.segment-card-topline {
  display: flex;
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.segment-card-copy {
  display: grid;
  gap: 4px;
}

.segment-card-copy p,
.segment-card-summary,
.segment-list-empty {
  color: var(--muted);
  line-height: 1.5;
}

.segment-card-metric {
  color: var(--ink-soft, var(--ink));
  font-weight: 600;
}
</style>