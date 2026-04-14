<script setup lang="ts">
import { computed, ref, watch } from 'vue';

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
  powerControlEnabled: boolean;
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

const summaryPills = computed(() => {
  return [
    { label: props.connectionLabel, tone: props.connectionTone },
    { label: props.runtimeLabel, tone: props.runtimeTone },
    { label: props.authorityLabel, tone: props.authorityTone },
  ].filter((item) => item.tone !== 'success');
});

const exceptionalNotifications = computed(() => props.notifications.filter((notification) => notification.tone !== 'success'));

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
    <div class="strip-controls">
      <div v-if="summaryPills.length > 0" class="strip-summary">
        <StatusPill
          v-for="status in summaryPills"
          :key="`${status.label}-${status.tone}`"
          :label="status.label"
          :tone="status.tone"
        />
      </div>

      <button
        class="power-toggle"
        type="button"
        :disabled="loading || power === 'unknown' || !powerControlEnabled"
        :aria-label="power === 'on' ? 'Turn global light off' : 'Turn global light on'"
        :data-active="power === 'on'"
        @click="emit('togglePower')"
      >
        <span class="control-icon" aria-hidden="true">⏻</span>
        <span>{{ power === 'on' ? 'Power on' : power === 'off' ? 'Power off' : 'Power unknown' }}</span>
      </button>

      <label class="brightness-control">
        <span class="brightness-label">
          <span class="control-icon" aria-hidden="true">☼</span>
          <span>Brightness</span>
        </span>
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

    <div v-if="exceptionalNotifications.length > 0" class="strip-notifications">
      <NotificationToast
        v-for="notification in exceptionalNotifications"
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
  gap: 6px;
  padding: 2px 0 0;
}

.strip-controls {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
  justify-content: flex-start;
}

.strip-summary {
  display: inline-flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px;
}

.power-toggle {
  min-height: 34px;
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 0 12px;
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
  flex: 1 1 220px;
  display: grid;
  gap: 2px;
}

.brightness-label {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  font-size: 0.74rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: var(--muted);
}

.control-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-width: 1em;
  font-size: 1rem;
  line-height: 1;
}

.brightness-slider {
  width: 100%;
}

.brightness-output {
  min-width: 48px;
  color: var(--ink);
  font-weight: 700;
  text-align: right;
}

.strip-notifications {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
}
</style>