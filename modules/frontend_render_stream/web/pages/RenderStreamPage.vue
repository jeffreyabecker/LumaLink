<script setup lang="ts">
import { computed, onMounted, onUnmounted } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';

import { useRenderStream } from '../composables/useRenderStream';

const {
    connected,
    sequence,
    segments,
    disconnect,
} = useRenderStream();

const connectionLabel = computed(() => connected.value ? 'Connected' : 'Disconnected');
const connectionTone = computed(() => connected.value ? 'success' : 'warning');
const segmentCountLabel = computed(() => `${segments.value.length} segment${segments.value.length === 1 ? '' : 's'}`);

function handleBeforeUnload()
{
    disconnect();
}

onMounted(() => {
    window.addEventListener('beforeunload', handleBeforeUnload);
});

onUnmounted(() => {
    window.removeEventListener('beforeunload', handleBeforeUnload);
    disconnect();
});
</script>

<template>
  <section class="render-stream-page">
    <header class="hero">
      <div>
        <p class="eyebrow">Tool</p>
        <h1>Render Stream</h1>
        <p class="lede">Inspect live render snapshots from the runtime websocket feed.</p>
      </div>

      <div class="connection-pill" :data-tone="connectionTone">{{ connectionLabel }}</div>
    </header>

    <section class="summary-grid" aria-label="Render stream summary">
      <article class="summary-card">
        <span class="summary-label">Sequence</span>
        <strong class="summary-value">{{ sequence ?? 'Waiting' }}</strong>
      </article>

      <article class="summary-card">
        <span class="summary-label">Segments</span>
        <strong class="summary-value">{{ segmentCountLabel }}</strong>
      </article>
    </section>

    <section class="segments-panel" aria-labelledby="render-stream-segments-title">
      <div class="panel-header">
        <div>
          <p class="eyebrow">Snapshot</p>
          <h2 id="render-stream-segments-title">Segment payloads</h2>
        </div>
      </div>

      <EmptyState
        v-if="segments.length === 0"
        :status="connected ? 'empty' : 'loading'"
        :message="connected ? 'No segment payloads have been received yet.' : 'Waiting for the render stream websocket to connect.'"
      />

      <ol v-else class="segment-list">
        <li v-for="segment in segments" :key="segment.segmentKey" class="segment-card">
          <div class="segment-heading">
            <h3>{{ segment.segmentKey }}</h3>
            <span>{{ segment.pixels.length }} bytes</span>
          </div>

          <dl class="segment-metadata">
            <div>
              <dt>Status</dt>
              <dd>{{ segment.enabled ? 'enabled' : 'disabled' }}</dd>
            </div>
            <div>
              <dt>Render mode</dt>
              <dd>{{ segment.renderMode }}</dd>
            </div>
            <div>
              <dt>Next frame index</dt>
              <dd>{{ segment.nextEligibleFrameIndex }}</dd>
            </div>
            <div>
              <dt>Pixel payload</dt>
              <dd>{{ segment.pixels.length }} bytes</dd>
            </div>
            <div>
              <dt>Output{{ segment.outputKeys.length === 1 ? '' : 's' }}</dt>
              <dd>{{ segment.outputKeys.length > 0 ? segment.outputKeys.join(', ') : '—' }}</dd>
            </div>
          </dl>
        </li>
      </ol>
    </section>
  </section>
</template>

<style scoped>
.render-stream-page {
  display: grid;
  gap: 20px;
}

.hero {
  display: flex;
  justify-content: space-between;
  gap: 16px;
  align-items: flex-start;
  padding: 24px;
  border: 1px solid var(--line);
  border-radius: 24px;
  background: linear-gradient(135deg, rgba(110 193 228 / 0.16), rgba(255 255 255 / 0.04));
}

.eyebrow {
  margin: 0 0 8px;
  color: var(--muted);
  font-size: 0.78rem;
  font-weight: 700;
  letter-spacing: 0.12em;
  text-transform: uppercase;
}

.hero h1,
.panel-header h2,
.segment-card h3 {
  margin: 0;
}

.lede {
  margin: 10px 0 0;
  max-width: 48ch;
  color: var(--muted);
}

.connection-pill {
  min-width: 124px;
  padding: 10px 14px;
  border-radius: 999px;
  border: 1px solid transparent;
  font-weight: 700;
  text-align: center;
}

.connection-pill[data-tone='success'] {
  background: rgba(70 186 120 / 0.14);
  border-color: rgba(70 186 120 / 0.35);
  color: #8ee5b0;
}

.connection-pill[data-tone='warning'] {
  background: rgba(245 166 35 / 0.16);
  border-color: rgba(245 166 35 / 0.35);
  color: #ffd38a;
}

.summary-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(180px, 1fr));
  gap: 14px;
}

.summary-card,
.segments-panel,
.segment-card {
  border: 1px solid var(--line);
  border-radius: 20px;
  background: var(--paper);
}

.summary-card {
  padding: 18px;
}

.summary-label {
  display: block;
  margin-bottom: 10px;
  color: var(--muted);
  font-size: 0.84rem;
}

.summary-value {
  font-size: 1.35rem;
}

.segments-panel {
  padding: 20px;
}

.panel-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 12px;
  margin-bottom: 18px;
}

.segment-list {
  display: grid;
  gap: 12px;
  margin: 0;
  padding: 0;
  list-style: none;
}

.segment-card {
  padding: 16px;
}

.segment-heading {
  display: flex;
  justify-content: space-between;
  gap: 16px;
  align-items: baseline;
}

.segment-heading span,
.segment-metadata dt {
  color: var(--muted);
}

.segment-metadata {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(180px, 1fr));
  gap: 12px;
  margin: 14px 0 0;
}

.segment-metadata dd {
  margin: 6px 0 0;
  font-weight: 700;
}

@media (max-width: 720px) {
  .hero {
    flex-direction: column;
  }

  .connection-pill {
    min-width: 0;
  }

  .segment-heading {
    flex-direction: column;
    align-items: flex-start;
  }
}
</style>