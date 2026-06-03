<template>
    <div class="render-stream-preview">
        <div
            v-for="segment in frame.segments"
            :key="segment.key"
            class="render-stream-preview__segment"
        >
            <div class="render-stream-preview__header">
                <span class="render-stream-preview__label">{{ segment.key }}</span>
                <span class="render-stream-preview__pixel-count">{{ segment.pixelCount }}px</span>
            </div>
            <canvas
                :ref="(el) => setCanvasRef(segment.key, el as HTMLCanvasElement)"
                class="render-stream-preview__canvas"
                width="1"
                height="16"
            />
        </div>
    </div>
</template>

<script setup lang="ts">
import { watch, ref, onMounted, nextTick } from 'vue';
import type { CapturedFrame, CapturedSegment } from '../composables/useRenderStream';

const props = defineProps<{
    frame: CapturedFrame;
}>();

const canvasRefs = ref<Map<string, HTMLCanvasElement>>(new Map());

function setCanvasRef(key: string, el: HTMLCanvasElement | null): void
{
    if (el !== null)
    {
        canvasRefs.value.set(key, el);
    }
    else
    {
        canvasRefs.value.delete(key);
    }
}

function hexToRgb(hex: string, offset: number): [number, number, number]
{
    const r = parseInt(hex.substring(offset, offset + 2), 16);
    const g = parseInt(hex.substring(offset + 2, offset + 4), 16);
    const b = parseInt(hex.substring(offset + 4, offset + 6), 16);
    return [r, g, b];
}

function renderSegment(canvas: HTMLCanvasElement, segment: CapturedSegment): void
{
    const pixelCount = segment.pixelCount;
    if (pixelCount === 0 || segment.pixels.length === 0)
    {
        return;
    }

    const ctx = canvas.getContext('2d');
    if (ctx === null)
    {
        return;
    }

    canvas.width = pixelCount;

    const stride = 10; // 5 channels × 2 hex chars
    for (let i = 0; i < pixelCount; i++)
    {
        const hexOffset = i * stride;
        if (hexOffset + 6 > segment.pixels.length)
        {
            break;
        }

        const [r, g, b] = hexToRgb(segment.pixels, hexOffset);
        ctx.fillStyle = `rgb(${r},${g},${b})`;
        ctx.fillRect(i, 0, 1, canvas.height);
    }
}

function renderAll(): void
{
    for (const segment of props.frame.segments)
    {
        const canvas = canvasRefs.value.get(segment.key);
        if (canvas !== undefined)
        {
            renderSegment(canvas, segment);
        }
    }
}

watch(() => props.frame, () =>
{
    nextTick(() => renderAll());
}, { deep: true });

onMounted(() =>
{
    nextTick(() => renderAll());
});
</script>

<style scoped>
.render-stream-preview {
    display: flex;
    flex-direction: column;
    gap: 12px;
}

.render-stream-preview__segment {
    display: flex;
    flex-direction: column;
    gap: 4px;
}

.render-stream-preview__header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    font-size: 0.85rem;
    color: var(--color-text-secondary);
}

.render-stream-preview__label {
    font-weight: 600;
}

.render-stream-preview__pixel-count {
    font-variant-numeric: tabular-nums;
}

.render-stream-preview__canvas {
    width: 100%;
    height: 16px;
    border-radius: 3px;
    image-rendering: pixelated;
}
</style>
