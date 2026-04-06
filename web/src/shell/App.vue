<script setup lang="ts">
import { computed, type Component } from 'vue';
import { RouterView } from 'vue-router';

import AppHeader from '@shell/components/AppHeader.vue';
import ControlStrip from '@shell/components/ControlStrip.vue';
import MobileDock from '@shell/components/MobileDock.vue';
import {
  createRouteNavigationEntries,
  getRootById,
  roots,
} from '@shell/navigation';
import { router } from '@src/router';

import { useShellState } from './composables/useShellState';

const props = defineProps<{
  page?: Component;
}>();

const shellState = useShellState();

const resolvedRoute = computed(() => {
  const currentRoute = router.currentRoute.value;
  if (currentRoute.matched.length > 0 || Object.keys(currentRoute.meta).length > 0)
  {
    return currentRoute;
  }

  return router.resolve(globalThis.location?.pathname ?? '/');
});

const currentRoot = computed(() => getRootById(shellState.navRoot.value || String(resolvedRoute.value.meta.navRoot ?? '')));
const routeEntries = computed(() => createRouteNavigationEntries(router.getRoutes()));
const currentEntries = computed(() => routeEntries.value.filter((entry) => entry.parentId === (shellState.navRoot.value || String(resolvedRoute.value.meta.navRoot ?? ''))));
const navigationRoots = computed(() => [...roots].sort((left, right) => left.order - right.order));
const pageTitle = computed(() => String(resolvedRoute.value.meta.navLabel ?? currentRoot.value?.label ?? 'PicoLED'));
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
    >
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
    </AppHeader>

    <div class="shell-body">
      <main class="shell-main" aria-label="Page content">
        <component :is="props.page" v-if="props.page" />
        <RouterView v-else />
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
      :roots="navigationRoots"
      :root-label="currentRoot?.label ?? 'Navigation'"
      :current-root-id="shellState.navRoot.value"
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
  grid-template-rows: auto 1fr;
  align-content: start;
  gap: 10px;
}

.shell-body {
  display: block;
}

.shell-main {
  min-width: 0;
}

@media (max-width: 720px) {
  .app-shell {
    gap: 8px;
    padding-bottom: 112px;
  }
}
</style>