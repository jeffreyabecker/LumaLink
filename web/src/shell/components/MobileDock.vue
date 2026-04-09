<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref, watch } from 'vue';
import { RouterLink } from 'vue-router';

import type { ShellNotification } from '@shell/composables/useNotifications';
import type { ShellNavigationEntry, ShellNavigationRoot } from '@shell/navigation';

import NotificationToast from './NotificationToast.vue';
import StatusPill from './StatusPill.vue';
import { getEntryHref, getRootHref } from '@shell/navigation';

const props = defineProps<{
  frameMode: 'closed' | 'nav' | 'brightness' | 'status';
  power: 'on' | 'off' | 'unknown';
  powerControlEnabled: boolean;
  brightness: number;
  brightnessMin: number;
  brightnessMax: number;
  brightnessEnabled: boolean;
  loading: boolean;
  statusLevel: 'loading' | 'healthy' | 'warning' | 'critical';
  statusSummary: string;
  connectionLabel: string;
  connectionTone: 'success' | 'warning' | 'danger' | 'loading';
  runtimeLabel: string;
  runtimeTone: 'success' | 'warning' | 'danger' | 'loading';
  authorityLabel: string;
  authorityTone: 'success' | 'warning' | 'danger' | 'loading';
  roots: ReadonlyArray<ShellNavigationRoot>;
  rootLabel: string;
  currentRootId: string;
  entries: ReadonlyArray<ShellNavigationEntry>;
  currentPage: string;
  notifications: ReadonlyArray<ShellNotification>;
}>();

const emit = defineEmits<{
  togglePower: [];
  commitBrightness: [brightness: number];
  dismissNotification: [notificationId: number];
  togglePanel: ['nav' | 'brightness' | 'status'];
  closePanel: [];
}>();

const sliderValue = ref(props.brightness);

watch(() => props.brightness, (nextBrightness) => {
  sliderValue.value = nextBrightness;
});

const alertVisible = computed(() => props.statusLevel === 'warning' || props.statusLevel === 'critical');
const brightnessPercent = computed(() => Math.round((Number(sliderValue.value) / Math.max(props.brightnessMax, 1)) * 100));
const orderedRoots = computed(() => [...props.roots].sort((left, right) => left.order - right.order));
const orderedEntries = computed(() => [...props.entries].sort((left, right) => left.order - right.order));

function handleKeydown(event: KeyboardEvent)
{
  if (event.key === 'Escape' && props.frameMode !== 'closed')
  {
    emit('closePanel');
  }
}

onMounted(() => {
  window.addEventListener('keydown', handleKeydown);
});

onBeforeUnmount(() => {
  window.removeEventListener('keydown', handleKeydown);
});
</script>

<template>
  <div class="mobile-dock-wrap">
    <div v-if="frameMode !== 'closed'" class="dock-backdrop" @click="emit('closePanel')" />

    <section v-if="frameMode !== 'closed'" class="dock-panel" :data-mode="frameMode">
      <header class="dock-panel-header">
        <h2 class="dock-panel-title">
          {{ frameMode === 'brightness' ? 'Brightness' : frameMode === 'status' ? 'Status' : rootLabel }}
        </h2>
        <button type="button" class="dock-panel-close" @click="emit('closePanel')">Close</button>
      </header>

      <div v-if="frameMode === 'brightness'" class="dock-panel-body">
        <p class="dock-panel-copy">{{ power === 'on' ? 'Global light is on.' : power === 'off' ? 'Global light is off.' : 'Global light state unavailable.' }}</p>
        <label class="dock-slider-wrap">
          <span class="sr-only">Brightness</span>
          <input
            v-model="sliderValue"
            class="dock-slider"
            type="range"
            :min="brightnessMin"
            :max="brightnessMax"
            :disabled="loading || !brightnessEnabled || power !== 'on'"
            @change="emit('commitBrightness', Number(sliderValue))"
          />
        </label>
        <p class="dock-metric">{{ brightnessPercent }}%</p>
      </div>

      <div v-else-if="frameMode === 'status'" class="dock-panel-body">
        <div class="dock-pill-row">
          <StatusPill :label="connectionLabel" :tone="connectionTone" />
          <StatusPill :label="runtimeLabel" :tone="runtimeTone" />
          <StatusPill :label="authorityLabel" :tone="authorityTone" />
        </div>
        <p class="dock-panel-copy">{{ statusSummary }}</p>
        <div v-if="notifications.length > 0" class="dock-notifications">
          <NotificationToast
            v-for="notification in notifications"
            :key="notification.id"
            :notification="notification"
            @dismiss="emit('dismissNotification', $event)"
          />
        </div>
      </div>

      <nav v-else class="dock-panel-body dock-nav" aria-label="Menu navigation">
        <div class="dock-root-links">
          <RouterLink
            v-for="root in orderedRoots"
            :key="root.id"
            class="dock-root-link"
            :class="{ 'is-current': root.id === currentRootId }"
            :to="getRootHref(root)"
            :aria-current="root.id === currentRootId ? 'page' : undefined"
          >
            {{ root.label }}
          </RouterLink>
        </div>

        <RouterLink
          v-for="entry in orderedEntries"
          :key="entry.id"
          class="dock-nav-link"
          :class="{ 'is-current': entry.id === currentPage }"
          :to="getEntryHref(entry)"
          :aria-current="entry.id === currentPage ? 'page' : undefined"
        >
          {{ entry.label }}
        </RouterLink>
      </nav>
    </section>

    <nav class="mobile-dock" aria-label="Quick controls">
      <button
        type="button"
        class="dock-button"
        :title="power === 'on' ? 'Power on' : power === 'off' ? 'Power off' : 'Power unavailable'"
        :data-active="power === 'on'"
        :disabled="loading || power === 'unknown' || !powerControlEnabled"
        @click="emit('togglePower')"
      >
        <span class="dock-button-icon" aria-hidden="true">⏻</span>
        <span class="dock-button-label sr-only">{{ power === 'on' ? 'Power on' : power === 'off' ? 'Power off' : 'Power unavailable' }}</span>
        <span class="dock-button-copy">Power</span>
      </button>

      <button type="button" class="dock-button" :title="`Brightness ${Math.round((brightness / Math.max(brightnessMax, 1)) * 100)}%`" :data-open="frameMode === 'brightness'" @click="emit('togglePanel', 'brightness')">
        <span class="dock-button-icon" aria-hidden="true">☼</span>
        <span class="dock-button-label sr-only">Brightness {{ Math.round((brightness / Math.max(brightnessMax, 1)) * 100) }}%</span>
        <span class="dock-button-metric">{{ Math.round((brightness / Math.max(brightnessMax, 1)) * 100) }}%</span>
        <span class="dock-button-copy">Brightness</span>
      </button>

      <button type="button" class="dock-button" :title="`Status ${statusLevel}`" :data-open="frameMode === 'status'" @click="emit('togglePanel', 'status')">
        <span class="dock-button-icon" aria-hidden="true">!</span>
        <span class="dock-button-label sr-only">
          Status {{ statusLevel }}
          <span v-if="alertVisible" class="dock-alert-dot" aria-hidden="true" />
        </span>
        <span class="dock-button-copy">Status</span>
      </button>

      <button type="button" class="dock-button" :title="`${rootLabel} menu`" :data-open="frameMode === 'nav'" @click="emit('togglePanel', 'nav')">
        <span class="dock-button-icon" aria-hidden="true">≡</span>
        <span class="dock-button-label sr-only">{{ rootLabel }} menu</span>
        <span class="dock-button-copy">Menu</span>
      </button>
    </nav>
  </div>
</template>

<style scoped>
.mobile-dock-wrap {
  position: fixed;
  inset: auto 0 0;
  z-index: 40;
  pointer-events: none;
}

.mobile-dock,
.dock-panel,
.dock-backdrop {
  pointer-events: auto;
}

.dock-backdrop {
  position: fixed;
  inset: 0;
  background: rgba(0 0 0 / 0.48);
}

.dock-panel {
  position: fixed;
  inset: auto 12px 96px;
  display: grid;
  gap: 14px;
  padding: 16px;
  border: 1px solid var(--line);
  border-radius: 24px;
  background: rgba(20 22 27 / 0.96);
  box-shadow: 0 24px 48px rgba(0 0 0 / 0.34);
}

.dock-panel-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
}

.dock-panel-title,
.dock-panel-copy,
.dock-metric {
  margin: 0;
}

.dock-panel-close {
  padding: 0;
  border: 0;
  background: transparent;
  color: var(--accent);
}

.dock-panel-body {
  display: grid;
  gap: 14px;
}

.dock-root-links {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
}

.dock-pill-row,
.dock-notifications,
.dock-nav {
  display: grid;
  gap: 10px;
}

.dock-root-link,
.dock-nav-link {
  display: block;
  padding: 12px 14px;
  border: 1px solid var(--line);
  border-radius: 16px;
  color: var(--ink);
  text-decoration: none;
}

.dock-root-link.is-current,
.dock-nav-link.is-current {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 14%, rgba(255 255 255 / 0.04));
}

.dock-slider {
  width: 100%;
}

.dock-metric {
  font-size: 1.6rem;
  font-weight: 700;
}

.mobile-dock {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 10px;
  padding: 12px;
}

.dock-button {
  min-height: 72px;
  display: grid;
  gap: 4px;
  align-content: center;
  padding: 10px 8px;
  border: 1px solid var(--line);
  border-radius: 22px;
  background: rgba(20 22 27 / 0.96);
  color: var(--ink);
}

.dock-button-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  font-size: 1.2rem;
  line-height: 1;
}

.dock-button-label,
.dock-button-metric {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 6px;
  font-size: 0.78rem;
  font-weight: 700;
  text-transform: capitalize;
}

.dock-button-copy {
  color: var(--muted);
  font-size: 0.74rem;
}

.dock-button[data-active='true'],
.dock-button[data-open='true'] {
  border-color: color-mix(in srgb, var(--accent) 34%, transparent);
}

.dock-alert-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--warm);
}

@media (min-width: 1025px) {
  .mobile-dock-wrap {
    display: none;
  }
}

@media (max-width: 720px) {
  .dock-button {
    min-height: 62px;
    padding: 8px 6px;
  }

  .dock-button-copy,
  .dock-button-metric {
    display: none;
  }
}
</style>