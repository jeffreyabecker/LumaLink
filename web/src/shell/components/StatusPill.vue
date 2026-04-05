<script setup lang="ts">
defineProps<{
  label: string;
  tone: 'success' | 'warning' | 'danger' | 'loading';
}>();
</script>

<template>
  <span class="status-pill" :data-tone="tone">{{ label }}</span>
</template>

<style scoped>
.status-pill {
  display: inline-flex;
  align-items: center;
  min-height: 34px;
  padding: 0 12px;
  border: 1px solid color-mix(in srgb, var(--pill-color) 30%, transparent);
  border-radius: 999px;
  background: color-mix(in srgb, var(--pill-color) 16%, rgba(255 255 255 / 0.04));
  color: var(--ink);
  font-size: 0.82rem;
  font-weight: 600;
  letter-spacing: 0.02em;
}

.status-pill[data-tone='success'] {
  --pill-color: var(--success);
}

.status-pill[data-tone='warning'] {
  --pill-color: var(--warm);
}

.status-pill[data-tone='danger'] {
  --pill-color: var(--danger);
}

.status-pill[data-tone='loading'] {
  --pill-color: var(--accent);
}
</style>