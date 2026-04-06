<script setup lang="ts">
withDefaults(defineProps<{
    status?: 'loading' | 'error' | 'empty';
    message: string;
    error?: string;
}>(), {
    status: 'empty',
    error: '',
});
</script>

<template>
  <section class="empty-state" :data-status="status">
    <div v-if="status === 'loading'" class="empty-state-spinner" aria-hidden="true" />

    <p class="empty-state-message">{{ message }}</p>
    <p v-if="status === 'error' && error" class="empty-state-error">{{ error }}</p>

    <div v-if="status === 'error' && $slots.retry" class="empty-state-actions">
      <slot name="retry" />
    </div>

    <div v-else-if="status === 'empty' && $slots.action" class="empty-state-actions">
      <slot name="action" />
    </div>
  </section>
</template>

<style scoped>
.empty-state {
  display: grid;
  justify-items: start;
  gap: 10px;
  padding: 22px;
  border: 1px dashed color-mix(in srgb, var(--line) 92%, transparent);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.03);
}

.empty-state-message,
.empty-state-error {
  margin: 0;
}

.empty-state-message {
  color: var(--ink);
  font-weight: 600;
}

.empty-state-error {
  color: var(--danger);
}

.empty-state-actions {
  display: flex;
  flex-wrap: wrap;
  gap: 10px;
}

.empty-state-spinner {
  width: 22px;
  height: 22px;
  border: 2px solid rgba(255 255 255 / 0.14);
  border-top-color: var(--accent);
  border-radius: 50%;
  animation: empty-state-spin 0.8s linear infinite;
}

@keyframes empty-state-spin {
  to {
    transform: rotate(360deg);
  }
}
</style>