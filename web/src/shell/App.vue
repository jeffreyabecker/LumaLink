<script setup lang="ts">
import { computed, type Component } from 'vue';
import { RouterView } from 'vue-router';
import { RouterLink } from 'vue-router';

import AppHeader from '@shell/components/AppHeader.vue';
import ControlStrip from '@shell/components/ControlStrip.vue';
import MobileDock from '@shell/components/MobileDock.vue';
import {
  createShellNavigationEntries,
  createRouteNavigationRoots,
  getRootById,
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
const routeEntries = computed(() => createShellNavigationEntries(router.getRoutes()));
const currentEntries = computed(() => routeEntries.value.filter((entry) => entry.parentId === (shellState.navRoot.value || String(resolvedRoute.value.meta.navRoot ?? ''))));
const navigationRoots = computed(() => createRouteNavigationRoots(router.getRoutes()));
const pageTitle = computed(() => String(resolvedRoute.value.meta.navLabel ?? currentRoot.value?.label ?? 'LumaLink'));
const authorityLabel = computed(() => shellState.overrideVisible.value ? shellState.overrideSummary.value : 'Local control');
const showHeaderMenu = computed(() => !shellState.isPhone.value && shellState.frameMode.value === 'nav');
</script>

<template>
  <div class="app-shell app-frame" :data-breakpoint="shellState.breakpoint.value">
    <div class="shell-header">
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
          :power-control-enabled="shellState.powerControlEnabled.value"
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

      <section v-if="showHeaderMenu" class="header-menu-panel" aria-label="Menu navigation">
        <div class="header-menu-roots">
          <RouterLink
            v-for="root in navigationRoots"
            :key="root.id"
            class="header-menu-root"
            :class="{ 'is-current': root.id === shellState.navRoot.value }"
            :to="root.destinationId === 'home' ? '/' : `/${root.destinationId}/`"
            :aria-current="root.id === shellState.navRoot.value ? 'page' : undefined"
            @click="shellState.closeFrame()"
          >
            {{ root.label }}
          </RouterLink>
        </div>

        <div v-if="currentEntries.length > 0" class="header-menu-entries">
          <RouterLink
            v-for="entry in currentEntries"
            :key="entry.id"
            class="header-menu-entry"
            :class="{ 'is-current': entry.id === shellState.currentPage.value }"
            :to="entry.path ?? '/'"
            :aria-current="entry.id === shellState.currentPage.value ? 'page' : undefined"
            @click="shellState.closeFrame()"
          >
            {{ entry.label }}
          </RouterLink>
        </div>
      </section>
    </div>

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
      :power-control-enabled="shellState.powerControlEnabled.value"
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

.shell-header {
  position: relative;
}

.header-menu-panel {
  display: grid;
  gap: 10px;
  position: absolute;
  top: calc(100% + 8px);
  right: 0;
  z-index: 20;
  width: min(420px, calc(100vw - 24px));
  padding: 14px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(20 22 27 / 0.96);
  box-shadow: 0 20px 40px rgba(0 0 0 / 0.28);
}

.header-menu-roots,
.header-menu-entries {
  display: flex;
  flex-wrap: wrap;
  justify-content: flex-start;
  align-items: flex-start;
  gap: 8px;
}

.header-menu-root,
.header-menu-entry {
  display: inline-flex;
  align-items: center;
  min-height: 34px;
  padding: 0 12px;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: rgba(255 255 255 / 0.04);
  color: var(--ink);
  text-decoration: none;
  font-weight: 600;
}

.header-menu-root.is-current,
.header-menu-entry.is-current {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 14%, rgba(255 255 255 / 0.04));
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

  .header-menu-panel {
    position: static;
    width: auto;
    margin-top: 8px;
  }
}
</style>