<script setup lang="ts">
import { computed, type Component } from 'vue';

import AppHeader from '@shell/components/AppHeader.vue';
import ControlStrip from '@shell/components/ControlStrip.vue';
import MobileDock from '@shell/components/MobileDock.vue';
import NavRail from '@shell/components/NavRail.vue';
import {
  getCurrentPageIdentity,
  getEntriesForRoot,
  getRootById,
} from '@shell/navigation';

import { useShellState } from './composables/useShellState';

const props = defineProps<{
  page: Component;
}>();

const shellState = useShellState();

function readMetaContent(name: string)
{
  return document
    .querySelector(`meta[name="${name}"]`)
    ?.getAttribute('content')
    ?.trim() ?? '';
}

const pageIdentity = getCurrentPageIdentity();
const currentRoot = computed(() => getRootById(shellState.navRoot.value || pageIdentity.navRoot));
const currentEntries = computed(() => getEntriesForRoot(shellState.navRoot.value || pageIdentity.navRoot));
const pageTitle = computed(() => readMetaContent('picoled:nav-label') || currentRoot.value?.label || 'PicoLED');
const authorityLabel = computed(() => shellState.overrideVisible.value ? shellState.overrideSummary.value : 'Local control');
</script>

<template>
  <div class="app-shell app-frame" :data-breakpoint="shellState.breakpoint.value">
    <AppHeader
      :title="pageTitle"
      :summary="shellState.statusSummary.value"
      :show-summary="shellState.isPhone.value"
      :menu-expanded="shellState.frameMode.value === 'nav'"
      @toggle-menu="shellState.toggleFrameMode('nav')"
    />

    <ControlStrip
      v-if="!shellState.isPhone.value"
      :connection-label="shellState.connectionLabel.value"
      :connection-tone="shellState.connectionTone.value"
      :runtime-label="shellState.runtimeLabel.value"
      :runtime-tone="shellState.runtimeTone.value"
      :authority-label="authorityLabel"
      :authority-tone="shellState.overrideTone.value"
      :power="shellState.power.value"
      :brightness="shellState.brightness.value"
      :brightness-min="shellState.brightnessRange.value.min"
      :brightness-max="shellState.brightnessRange.value.max"
      :brightness-enabled="shellState.brightnessEnabled.value"
      :loading="shellState.globalLightLoading.value"
      :notifications="shellState.notifications.value"
      @toggle-power="shellState.setPower(shellState.power.value === 'on' ? 'off' : 'on')"
      @commit-brightness="shellState.setBrightness($event)"
      @dismiss-notification="shellState.dismissNotification($event)"
    />

    <div class="shell-body">
      <NavRail
        v-if="shellState.isDesktop.value"
        :root-label="currentRoot?.label ?? 'Navigation'"
        :entries="currentEntries"
        :current-page="shellState.currentPage.value"
      />

      <main class="shell-main" aria-label="Page content">
        <component :is="props.page" />
      </main>
    </div>

    <MobileDock
      v-if="!shellState.isDesktop.value"
      :frame-mode="shellState.frameMode.value"
      :power="shellState.power.value"
      :brightness="shellState.brightness.value"
      :brightness-min="shellState.brightnessRange.value.min"
      :brightness-max="shellState.brightnessRange.value.max"
      :brightness-enabled="shellState.brightnessEnabled.value"
      :loading="shellState.globalLightLoading.value"
      :status-level="shellState.statusLevel.value"
      :status-summary="shellState.statusSummary.value"
      :connection-label="shellState.connectionLabel.value"
      :connection-tone="shellState.connectionTone.value"
      :runtime-label="shellState.runtimeLabel.value"
      :runtime-tone="shellState.runtimeTone.value"
      :authority-label="authorityLabel"
      :authority-tone="shellState.overrideTone.value"
      :root-label="currentRoot?.label ?? 'Navigation'"
      :entries="currentEntries"
      :current-page="shellState.currentPage.value"
      :notifications="shellState.notifications.value"
      @toggle-power="shellState.setPower(shellState.power.value === 'on' ? 'off' : 'on')"
      @commit-brightness="shellState.setBrightness($event)"
      @dismiss-notification="shellState.dismissNotification($event)"
      @toggle-panel="shellState.toggleFrameMode($event)"
      @close-panel="shellState.closeFrame()"
    />
  </div>
</template>

<style scoped>
.app-shell {
  min-height: 100vh;
  display: grid;
  gap: 18px;
}

.shell-body {
  display: grid;
  grid-template-columns: 280px minmax(0, 1fr);
  align-items: start;
  gap: var(--shell-gap);
}

.shell-main {
  min-width: 0;
}

@media (max-width: 1024px) {
  .shell-body {
    grid-template-columns: minmax(0, 1fr);
  }
}

@media (max-width: 720px) {
  .app-shell {
    gap: 14px;
    padding-bottom: 112px;
  }
}
</style>