<script setup lang="ts">
import { computed } from 'vue';
import { RouterLink } from 'vue-router';

import EmptyState from '@src/components/EmptyState.vue';
import { router } from '@src/router';
import { createShellNavigationEntries, getEntryHref } from '@shell/navigation';

const props = defineProps<{
  rootId: string;
  emptyMessage: string;
}>();

const navigationEntries = computed(() => createShellNavigationEntries(router.getRoutes())
  .filter((entry) => entry.parentId === props.rootId && entry.id !== props.rootId.replace('root.', ''))
  .sort((left, right) => left.order - right.order));
</script>

<template>
  <section class="navigation-overview">
    <div v-if="navigationEntries.length > 0" class="navigation-overview-grid">
      <RouterLink
        v-for="entry in navigationEntries"
        :key="entry.id"
        :to="getEntryHref(entry)"
        class="navigation-card"
      >
        <span class="navigation-card-icon" aria-hidden="true">
          <img
            v-if="entry.iconPath"
            :src="entry.iconPath"
            alt=""
            class="navigation-card-icon-image"
          >
          <span v-else class="navigation-card-icon-fallback">{{ entry.label.slice(0, 1) }}</span>
        </span>
        <span class="navigation-card-copy">
          <h3>{{ entry.label }}</h3>
          <p v-if="entry.description" class="navigation-card-description">{{ entry.description }}</p>
        </span>
      </RouterLink>
    </div>

    <EmptyState
      v-else
      status="empty"
      :message="emptyMessage"
    />
  </section>
</template>

<style scoped>
.navigation-overview {
  display: grid;
  gap: 18px;
}

.navigation-overview-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
  gap: 16px;
}

.navigation-card {
  display: grid;
  grid-template-columns: auto 1fr;
  align-items: center;
  gap: 14px;
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  text-decoration: none;
}

.navigation-card h3,
.navigation-card-description {
  margin: 0;
}

.navigation-card-copy {
  display: grid;
  gap: 6px;
}

.navigation-card-description {
  color: var(--muted);
  line-height: 1.45;
  font-size: 0.95rem;
}

.navigation-card-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 40px;
  height: 40px;
  border-radius: 12px;
  background: rgba(255 255 255 / 0.08);
  color: var(--accent);
}

.navigation-card-icon-image {
  width: 22px;
  height: 22px;
  display: block;
}

.navigation-card-icon-fallback {
  font-size: 0.95rem;
  font-weight: 700;
  line-height: 1;
}
</style>