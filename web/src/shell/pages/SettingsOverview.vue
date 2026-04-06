<script setup lang="ts">
import { computed } from 'vue';
import { RouterLink } from 'vue-router';

import EmptyState from '@src/components/EmptyState.vue';
import { router } from '@src/router';
import { createRouteNavigationEntries, getEntryHref } from '@shell/navigation';

const settingsEntries = computed(() => createRouteNavigationEntries(router.getRoutes())
  .filter((entry) => entry.parentId === 'root.settings' && entry.id !== 'settings')
    .sort((left, right) => left.order - right.order));
</script>

<template>
  <section class="settings-overview">
    <header class="settings-overview-header">
      <p class="settings-overview-kicker">Settings</p>
      <h2 class="settings-overview-title">Settings overview</h2>
      <p class="settings-overview-copy">Module-contributed settings pages appear here as they are added to the Vue router migration.</p>
    </header>

    <div v-if="settingsEntries.length > 0" class="settings-overview-grid">
      <RouterLink
        v-for="entry in settingsEntries"
        :key="entry.id"
        :to="getEntryHref(entry)"
        class="settings-card"
      >
        <h3>{{ entry.label }}</h3>
      </RouterLink>
    </div>

    <EmptyState
      v-else
      status="empty"
      message="No settings pages are registered yet."
    />
  </section>
</template>

<style scoped>
.settings-overview {
  display: grid;
  gap: 18px;
}

.settings-overview-header,
.settings-card {
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.settings-overview-header {
  display: grid;
  gap: 8px;
  background:
    linear-gradient(135deg, rgba(110 193 228 / 0.15), transparent 45%),
    linear-gradient(180deg, rgba(255 255 255 / 0.08), rgba(255 255 255 / 0.04));
}

.settings-overview-kicker,
.settings-overview-title,
.settings-overview-copy,
.settings-card h3 {
  margin: 0;
}

.settings-overview-kicker {
  color: var(--accent);
  font-size: 0.78rem;
  font-weight: 700;
  letter-spacing: 0.1em;
  text-transform: uppercase;
}

.settings-overview-title {
  font-size: clamp(1.4rem, 2.6vw, 2.2rem);
}

.settings-overview-copy {
  color: var(--muted);
  line-height: 1.5;
}

.settings-overview-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
  gap: 16px;
}

.settings-card {
  color: var(--ink);
  text-decoration: none;
}
</style>