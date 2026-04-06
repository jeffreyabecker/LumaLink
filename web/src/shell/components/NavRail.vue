<script setup lang="ts">
import { computed } from 'vue';
import { RouterLink } from 'vue-router';

import type { ShellNavigationEntry } from '@shell/navigation';
import { getEntryHref } from '@shell/navigation';

const props = defineProps<{
  rootLabel: string;
  entries: ReadonlyArray<ShellNavigationEntry>;
  currentPage: string;
  pendingPageId?: string;
}>();

const orderedEntries = computed(() => [...props.entries].sort((left, right) => left.order - right.order));
</script>

<template>
  <nav class="nav-rail" aria-label="Section navigation">
    <p class="nav-heading">{{ rootLabel }}</p>
    <RouterLink
      v-for="entry in orderedEntries"
      :key="entry.id"
      class="nav-link"
      :class="{
        'is-current': entry.id === currentPage,
        'is-pending': pendingPageId === entry.id,
      }"
      :to="getEntryHref(entry)"
      :aria-current="entry.id === currentPage ? 'page' : undefined"
    >
      {{ entry.label }}
    </RouterLink>
  </nav>
</template>

<style scoped>
.nav-rail {
  display: grid;
  gap: 10px;
  padding: 18px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.04);
  position: sticky;
  top: 24px;
}

.nav-heading {
  margin: 0 0 4px;
  color: var(--muted);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.1em;
  text-transform: uppercase;
}

.nav-link {
  display: block;
  padding: 12px 14px;
  border: 1px solid transparent;
  border-radius: 16px;
  color: var(--ink);
  text-decoration: none;
  font-weight: 600;
}

.nav-link:hover,
.nav-link.is-pending {
  border-color: var(--line);
  background: rgba(255 255 255 / 0.05);
}

.nav-link.is-current {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  background: color-mix(in srgb, var(--accent) 14%, rgba(255 255 255 / 0.04));
}
</style>