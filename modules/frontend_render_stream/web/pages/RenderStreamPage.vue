<script setup lang="ts">
import { computed, onMounted, onUnmounted, watch } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';

import { useRenderStream, type RenderStreamSegment } from '../composables/useRenderStream';

const {
  connected,
  segments,
  disconnect,
} = useRenderStream({ debug: true });

const PackedPixelBytes = 4;
const PreviewMaxPixels = 192;
const PreviewMaxColumns = 48;
const PreviewCellSize = 8;
const PreviewCellGap = 2;
const connectionLabel = computed(() => connected.value ? 'Connected' : 'Disconnected');
const connectionTone = computed(() => connected.value ? 'success' : 'warning');
const segmentEntries = computed(() => Array.from(segments.value.values()));
const previewCanvases = new Map<string, HTMLCanvasElement>();
const previewCanvasRefCallbacks = new Map<string, (element: Element | null) => void>();
const lastDrawnPixels = new Map<string, Uint8Array>();
const lastDrawnSequences = new Map<string, number>();

let redrawFrame: number | null = null;
let redrawAllSegments = false;
const pendingRedrawSegmentKeys = new Set<string>();

function packedPixelCount(pixels: Uint8Array)
{
  return Math.floor(pixels.length / PackedPixelBytes);
}

function readPackedPixelRgb8(view: DataView, pixelIndex: number)
{
  const byteOffset = pixelIndex * PackedPixelBytes;
  return {
    red: view.getUint8(byteOffset + 0),
    green: view.getUint8(byteOffset + 1),
    blue: view.getUint8(byteOffset + 2),
  };
}

function previewSampleCount(pixels: Uint8Array, maxPixels = PreviewMaxPixels)
{
  const pixelCount = packedPixelCount(pixels);
  if (pixelCount === 0)
  {
    return 0;
  }

  return Math.min(maxPixels, pixelCount);
}

function previewDimensions(pixels: Uint8Array)
{
  const previewCount = previewSampleCount(pixels);
  if (previewCount === 0)
  {
    return {
      width: 0,
      height: 0,
      columns: 0,
    };
  }

  const columns = Math.min(PreviewMaxColumns, previewCount);
  const rows = Math.ceil(previewCount / columns);
  return {
    width: columns * PreviewCellSize + Math.max(0, columns - 1) * PreviewCellGap,
    height: rows * PreviewCellSize + Math.max(0, rows - 1) * PreviewCellGap,
    columns,
  };
}

function clearPreviewCanvas(canvas: HTMLCanvasElement)
{
  const context = canvas.getContext('2d');
  if (!context)
  {
    return;
  }

  context.clearRect(0, 0, canvas.width, canvas.height);
}

function drawPreviewCanvas(canvas: HTMLCanvasElement, pixels: Uint8Array)
{
  const previewCount = previewSampleCount(pixels);
  const dimensions = previewDimensions(pixels);
  if (previewCount === 0 || dimensions.columns === 0)
  {
    if (canvas.width !== 0)
    {
      canvas.width = 0;
    }
    if (canvas.height !== 0)
    {
      canvas.height = 0;
    }
    if (canvas.style.width !== '0px')
    {
      canvas.style.width = '0px';
    }
    if (canvas.style.height !== '0px')
    {
      canvas.style.height = '0px';
    }
    clearPreviewCanvas(canvas);
    return;
  }

  const devicePixelRatio = typeof window === 'undefined' ? 1 : Math.max(window.devicePixelRatio || 1, 1);
  const nextWidth = Math.max(1, Math.floor(dimensions.width * devicePixelRatio));
  const nextHeight = Math.max(1, Math.floor(dimensions.height * devicePixelRatio));
  const nextStyleWidth = `${dimensions.width}px`;
  const nextStyleHeight = `${dimensions.height}px`;
  if (canvas.width !== nextWidth)
  {
    canvas.width = nextWidth;
  }
  if (canvas.height !== nextHeight)
  {
    canvas.height = nextHeight;
  }
  if (canvas.style.width !== nextStyleWidth)
  {
    canvas.style.width = nextStyleWidth;
  }
  if (canvas.style.height !== nextStyleHeight)
  {
    canvas.style.height = nextStyleHeight;
  }

  const context = canvas.getContext('2d');
  if (!context)
  {
    return;
  }

  context.setTransform(devicePixelRatio, 0, 0, devicePixelRatio, 0, 0);
  context.clearRect(0, 0, dimensions.width, dimensions.height);

  const view = new DataView(pixels.buffer, pixels.byteOffset, pixels.byteLength);
  const pixelCount = packedPixelCount(pixels);

  for (let previewIndex = 0; previewIndex < previewCount; previewIndex += 1)
  {
    const sampleIndex = Math.floor((previewIndex * pixelCount) / previewCount);
    const pixel = readPackedPixelRgb8(view, sampleIndex);
    const column = previewIndex % dimensions.columns;
    const row = Math.floor(previewIndex / dimensions.columns);
    const x = column * (PreviewCellSize + PreviewCellGap);
    const y = row * (PreviewCellSize + PreviewCellGap);

    context.globalAlpha = pixel.red > 0 || pixel.green > 0 || pixel.blue > 0 ? 1 : 0.2;
    context.fillStyle = `rgb(${pixel.red} ${pixel.green} ${pixel.blue})`;
    context.fillRect(x, y, PreviewCellSize, PreviewCellSize);
  }

  context.globalAlpha = 1;
}

function setPreviewCanvas(segmentKey: string, element: Element | null)
{
  if (element instanceof HTMLCanvasElement)
  {
    previewCanvases.set(segmentKey, element);
    lastDrawnPixels.delete(segmentKey);
    lastDrawnSequences.delete(segmentKey);
    scheduleCanvasRedraw([segmentKey]);
    return;
  }

  previewCanvases.delete(segmentKey);
  lastDrawnPixels.delete(segmentKey);
  lastDrawnSequences.delete(segmentKey);
}

function previewCanvasRef(segmentKey: string)
{
  const cachedCallback = previewCanvasRefCallbacks.get(segmentKey);
  if (cachedCallback)
  {
    return cachedCallback;
  }

  const callback = (element: Element | null) => {
    setPreviewCanvas(segmentKey, element);
  };

  previewCanvasRefCallbacks.set(segmentKey, callback);
  return callback;
}

function cancelScheduledRedraw()
{
  if (redrawFrame !== null)
  {
    if (typeof window !== 'undefined' && typeof window.cancelAnimationFrame === 'function')
    {
      window.cancelAnimationFrame(redrawFrame);
    }
    else
    {
      clearTimeout(redrawFrame);
    }

    redrawFrame = null;
  }
}

function flushCanvasRedraw()
{
  redrawFrame = null;

  const liveSegmentKeys = new Set(segments.value.keys());
  for (const segmentKey of previewCanvases.keys())
  {
    if (!liveSegmentKeys.has(segmentKey))
    {
      previewCanvases.delete(segmentKey);
      previewCanvasRefCallbacks.delete(segmentKey);
      lastDrawnPixels.delete(segmentKey);
      lastDrawnSequences.delete(segmentKey);
    }
  }

  const segmentsToDraw = redrawAllSegments
    ? Array.from(segments.value.keys())
    : Array.from(pendingRedrawSegmentKeys);

  // eslint-disable-next-line no-console
  console.debug('[RenderStreamPage] flushCanvasRedraw', { redrawAllSegments, segmentsToDrawCount: segmentsToDraw.length });

  redrawAllSegments = false;
  pendingRedrawSegmentKeys.clear();

  for (const segmentKey of segmentsToDraw)
  {
    const segment = segments.value.get(segmentKey);
    const canvas = previewCanvases.get(segmentKey);
    if (!segment || !canvas)
    {
      continue;
    }

    if (lastDrawnSequences.get(segmentKey) === segment.sequence && lastDrawnPixels.get(segmentKey) === segment.pixels)
    {
      continue;
    }

    drawPreviewCanvas(canvas, segment.pixels);
    lastDrawnPixels.set(segmentKey, segment.pixels);
    lastDrawnSequences.set(segmentKey, segment.sequence);
  }
}

function scheduleCanvasRedraw(segmentKeys?: Iterable<string>)
{
  if (!segmentKeys)
  {
    redrawAllSegments = true;
  }
  else if (!redrawAllSegments)
  {
    for (const segmentKey of segmentKeys)
    {
      pendingRedrawSegmentKeys.add(segmentKey);
    }
  }

  if (redrawFrame !== null)
  {
    return;
  }

  if (typeof window !== 'undefined' && typeof window.requestAnimationFrame === 'function')
  {
    redrawFrame = window.requestAnimationFrame(() => {
      flushCanvasRedraw();
    });
    return;
  }

  redrawFrame = setTimeout(() => {
    flushCanvasRedraw();
  }, 0) as unknown as number;
}


function handleBeforeUnload()
{
    disconnect();
}

onMounted(() => {
    window.addEventListener('beforeunload', handleBeforeUnload);
  scheduleCanvasRedraw();
  // eslint-disable-next-line no-console
  console.debug('[RenderStreamPage] mounted', { connected: connected.value, segments: segments.value.size });
});

onUnmounted(() => {
    window.removeEventListener('beforeunload', handleBeforeUnload);
  cancelScheduledRedraw();
  lastDrawnPixels.clear();
  lastDrawnSequences.clear();
  previewCanvases.clear();
  previewCanvasRefCallbacks.clear();
    disconnect();
});

watch(segments, (nextSegments: Map<string, RenderStreamSegment>, previousSegments: Map<string, RenderStreamSegment>) => {
  const changedSegmentKeys = new Set<string>();

  for (const [segmentKey, segment] of nextSegments)
  {
    const previousSegment = previousSegments.get(segmentKey);
    if (!previousSegment || previousSegment.sequence !== segment.sequence)
    {
      changedSegmentKeys.add(segmentKey);
    }
  }

  for (const removedSegmentKey of previousSegments.keys())
  {
    if (!nextSegments.has(removedSegmentKey))
    {
      changedSegmentKeys.add(removedSegmentKey);
    }
  }

  scheduleCanvasRedraw(changedSegmentKeys);
  // eslint-disable-next-line no-console
  console.debug('[RenderStreamPage] segments changed', { next: nextSegments.size, previous: previousSegments.size, changed: Array.from(changedSegmentKeys) });
}, {
  flush: 'post',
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
        v-if="segmentEntries.length === 0"
        :status="connected ? 'empty' : 'loading'"
        :message="connected ? 'No segment payloads have been received yet.' : 'Waiting for the render stream websocket to connect.'"
      />

      <ol v-else class="segment-list">
        <li v-for="segment in segmentEntries" :key="segment.segmentKey" class="segment-card">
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
              <canvas :ref="previewCanvasRef(segment.segmentKey)" class="pixel-canvas" />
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
  display: flex;
  justify-content: flex-start;
  padding: 8px;
  border-radius: 12px;
  border: 1px solid var(--line);
  background: rgba(0 0 0 / 0.14);
  box-shadow: inset 0 0 0 1px rgba(255 255 255 / 0.04);
  overflow-x: auto;
}

.pixel-canvas {
  display: block;
  max-width: 100%;
  image-rendering: pixelated;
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