<script setup lang="ts">
import { computed, onMounted, onUnmounted } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';

import { useRenderStream } from '../composables/useRenderStream';

const {
    connected,
    segments,
    disconnect,
} = useRenderStream();

const PackedPixelBytes = 8;

const connectionLabel = computed(() => connected.value ? 'Connected' : 'Disconnected');
const connectionTone = computed(() => connected.value ? 'success' : 'warning');

type PreviewPixel = {
  red: number;
  green: number;
  blue: number;
  hasLight: boolean;
};

function packedPixelCount(pixels: Uint8Array)
{
  return Math.floor(pixels.length / PackedPixelBytes);
}

function readPackedPixel(pixels: Uint8Array, pixelIndex: number): PreviewPixel | null
{
  const byteOffset = pixelIndex * PackedPixelBytes;
  if (byteOffset + PackedPixelBytes > pixels.length)
  {
    return null;
  }

  const view = new DataView(pixels.buffer, pixels.byteOffset, pixels.byteLength);
  const blue16 = view.getUint16(byteOffset + 0, true);
  const green16 = view.getUint16(byteOffset + 2, true);
  const red16 = view.getUint16(byteOffset + 4, true);

  const toChannel8 = (value16: number) => Math.round((value16 * 255) / 65535);
  return {
    red: toChannel8(red16),
    green: toChannel8(green16),
    blue: toChannel8(blue16),
    hasLight: red16 > 0 || green16 > 0 || blue16 > 0,
  };
}

function previewPixels(pixels: Uint8Array, maxPixels = 192)
{
  const pixelCount = packedPixelCount(pixels);
  if (pixelCount === 0)
  {
    return [] as PreviewPixel[];
  }

  const previewCount = Math.min(maxPixels, pixelCount);
  const renderedPixels: PreviewPixel[] = [];
  for (let previewIndex = 0; previewIndex < previewCount; previewIndex += 1)
  {
    const sampleIndex = Math.floor((previewIndex * pixelCount) / previewCount);
    const pixel = readPackedPixel(pixels, sampleIndex);
    if (!pixel)
    {
      continue;
    }

    renderedPixels.push(pixel);
  }

  return renderedPixels;
}

function previewPixelStyle(pixel: PreviewPixel)
{
  return {
    backgroundColor: `rgb(${pixel.red} ${pixel.green} ${pixel.blue})`,
    opacity: pixel.hasLight ? '1' : '0.2',
  };
}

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
            <div class="segment-heading-meta">
              <span class="status-pill" :data-tone="segment.enabled ? 'enabled' : 'disabled'">
                {{ segment.enabled ? 'enabled' : 'disabled' }}
              </span>
              <span>{{ packedPixelCount(segment.pixels) }} px</span>
            </div>
          </div>

          <div class="segment-visualization" aria-label="Segment render visualization">
            <div v-if="packedPixelCount(segment.pixels) > 0" class="pixel-grid">
              <div
                v-for="(pixel, pixelIndex) in previewPixels(segment.pixels)"
                :key="`${segment.segmentKey}-${pixelIndex}`"
                class="pixel-cell"
                :style="previewPixelStyle(pixel)"
              />
            </div>
            <p v-else class="pixel-empty">No rendered pixels.</p>
          </div>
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

.segments-panel,
.segment-card {
  border: 1px solid var(--line);
  border-radius: 20px;
  background: var(--paper);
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

.segment-heading-meta {
  display: flex;
  align-items: center;
  gap: 10px;
}

.status-pill {
  padding: 4px 10px;
  border-radius: 999px;
  border: 1px solid transparent;
  font-size: 0.78rem;
  font-weight: 700;
  letter-spacing: 0.02em;
  text-transform: uppercase;
}

.status-pill[data-tone='enabled'] {
  background: rgba(70 186 120 / 0.14);
  border-color: rgba(70 186 120 / 0.35);
  color: #8ee5b0;
}

.status-pill[data-tone='disabled'] {
  background: rgba(245 166 35 / 0.16);
  border-color: rgba(245 166 35 / 0.35);
  color: #ffd38a;
}

.segment-visualization {
  margin-top: 12px;
}

.pixel-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(8px, 1fr));
  gap: 2px;
  padding: 8px;
  border-radius: 12px;
  border: 1px solid var(--line);
  background: rgba(0 0 0 / 0.14);
  box-shadow: inset 0 0 0 1px rgba(255 255 255 / 0.04);
}

.pixel-cell {
  aspect-ratio: 1;
  min-height: 8px;
  border-radius: 2px;
}

.pixel-empty {
  margin: 0;
  color: var(--muted);
}

.segment-heading span {
  color: var(--muted);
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