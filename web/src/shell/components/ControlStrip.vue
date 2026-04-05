<script setup lang="ts">
import { ref, watch } from 'vue';

import type { ShellNotification } from '@shell/composables/useNotifications';

import NotificationToast from './NotificationToast.vue';
import StatusPill from './StatusPill.vue';

const props = defineProps<{
  connectionLabel: string;
  connectionTone: 'success' | 'warning' | 'danger' | 'loading';
  runtimeLabel: string;
  runtimeTone: 'success' | 'warning' | 'danger' | 'loading';
  authorityLabel: string;
  authorityTone: 'success' | 'warning' | 'danger' | 'loading';
  power: 'on' | 'off' | 'unknown';
  brightness: number;
  brightnessMin: number;
  brightnessMax: number;
  brightnessEnabled: boolean;
  loading: boolean;
  notifications: ReadonlyArray<ShellNotification>;
}>();

const emit = defineEmits<{
  togglePower: [];
  commitBrightness: [brightness: number];
  dismissNotification: [notificationId: number];
}>();

const sliderValue = ref(props.brightness);

watch(() => props.brightness, (nextBrightness) => {
  sliderValue.value = nextBrightness;
});

function commitBrightness()
{
  emit('commitBrightness', Number(sliderValue.value));
}
</script>

<template>
  <section class="control-strip" aria-label="Shell controls">
    <div class="strip-summary">
      <StatusPill :label="connectionLabel" :tone="connectionTone" />
      <StatusPill :label="runtimeLabel" :tone="runtimeTone" />
      <StatusPill :label="authorityLabel" :tone="authorityTone" />
    </div>

    <div class="strip-controls">
      <button
        class="power-toggle"
        type="button"
        :disabled="loading || power === 'unknown'"
        :aria-label="power === 'on' ? 'Turn global light off' : 'Turn global light on'"
        :data-active="power === 'on'"
        @click="emit('togglePower')"
      >
        {{ power === 'on' ? 'Power on' : power === 'off' ? 'Power off' : 'Power unknown' }}
      </button>

      <label class="brightness-control">
        <span class="brightness-label">Brightness</span>
        <input
          v-model="sliderValue"
          class="brightness-slider"
          type="range"
          :min="brightnessMin"
          :max="brightnessMax"
          :disabled="loading || !brightnessEnabled || power !== 'on'"
          @change="commitBrightness"
        />
      </label>

      <output class="brightness-output">{{ Math.round((Number(sliderValue) / Math.max(brightnessMax, 1)) * 100) }}%</output>
    </div>

    <div v-if="notifications.length > 0" class="strip-notifications">
      <NotificationToast
        v-for="notification in notifications"
        :key="notification.id"
        :notification="notification"
        @dismiss="emit('dismissNotification', $event)"
      />
    </div>
  </section>
</template>

<style scoped>
.control-strip {
  display: grid;
  gap: 16px;
  padding: 18px 20px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.strip-summary,
.strip-controls {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 12px;
}

.strip-controls {
  justify-content: space-between;
}

.power-toggle {
  min-height: 44px;
  padding: 0 16px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.06);
  color: var(--ink);
  font-weight: 700;
  cursor: pointer;
}

.power-toggle[data-active='true'] {
  border-color: color-mix(in srgb, var(--success) 40%, transparent);
  background: color-mix(in srgb, var(--success) 16%, rgba(255 255 255 / 0.06));
}

.brightness-control {
  flex: 1 1 280px;
  display: grid;
  gap: 8px;
}

.brightness-label {
  font-size: 0.78rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: var(--muted);
}

.brightness-slider {
  width: 100%;
}

.brightness-output {
  min-width: 54px;
  color: var(--ink);
  font-weight: 700;
  text-align: right;
}

.strip-notifications {
  display: grid;
  gap: 10px;
}
</style>