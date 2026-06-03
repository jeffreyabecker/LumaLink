<template>
    <div class="render-stream-page">
        <div class="render-stream-page__controls">
            <button
                v-if="!connected"
                class="render-stream-page__btn render-stream-page__btn--connect"
                @click="connect"
            >
                Connect
            </button>
            <button
                v-else
                class="render-stream-page__btn render-stream-page__btn--disconnect"
                @click="disconnect"
            >
                Disconnect
            </button>
            <span class="render-stream-page__status" :class="statusClass">
                {{ statusText }}
            </span>
        </div>

        <p v-if="showHint" class="render-stream-page__hint">
            Connect to the render stream to see live pixel output for configured segments.
            Frames are pushed in real time from the device render pipeline.
        </p>

        <RenderStreamPreview
            v-if="latestFrame !== null"
            :frame="latestFrame"
        />
    </div>
</template>

<script setup lang="ts">
import { computed } from 'vue';
import { useRenderStream } from '../composables/useRenderStream';
import RenderStreamPreview from '../components/RenderStreamPreview.vue';

const { connected, reconnecting, latestFrame, connect, disconnect } = useRenderStream();

const showHint = computed(() => !connected.value && !reconnecting.value);

const statusText = computed(() =>
{
    if (connected.value)
    {
        return `Connected · tick ${latestFrame.value?.tick ?? '—'}`;
    }

    if (reconnecting.value)
    {
        return 'Reconnecting…';
    }

    return 'Disconnected';
});

const statusClass = computed(() =>
({
    'render-stream-page__status--connected': connected.value,
    'render-stream-page__status--reconnecting': reconnecting.value,
}));

connect();
</script>

<style scoped>
.render-stream-page {
    display: flex;
    flex-direction: column;
    gap: 16px;
}

.render-stream-page__controls {
    display: flex;
    align-items: center;
    gap: 12px;
}

.render-stream-page__btn {
    padding: 6px 16px;
    border: 1px solid var(--color-border);
    border-radius: 4px;
 

.render-stream-page__status--reconnecting {
    color: var(--color-warning, #cc0);
}   background: var(--color-surface);
    color: var(--color-text);
    cursor: pointer;
    font-size: 0.9rem;
}

.render-stream-page__btn--connect {
    background: var(--color-accent);
    color: #fff;
    border-color: var(--color-accent);
}

.render-stream-page__btn--disconnect {
    background: var(--color-surface);
    color: var(--color-text);
}

.render-stream-page__status {
    font-size: 0.85rem;
    color: var(--color-text-secondary);
    font-variant-numeric: tabular-nums;
}

.render-stream-page__status--connected {
    color: var(--color-accent);
}

.render-stream-page__hint {
    font-size: 0.9rem;
    color: var(--color-text-secondary);
    max-width: 480px;
    line-height: 1.5;
}
</style>
