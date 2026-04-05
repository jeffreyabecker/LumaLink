<script setup lang="ts">
import type { ShellNotification } from '@shell/composables/useNotifications';

const props = defineProps<{
  notification: ShellNotification;
}>();

const emit = defineEmits<{
  dismiss: [notificationId: number];
}>();
</script>

<template>
  <article class="notification-toast" :data-tone="props.notification.tone" role="status" aria-live="polite">
    <p class="notification-message">{{ props.notification.message }}</p>
    <button
      class="notification-dismiss"
      type="button"
      aria-label="Dismiss notification"
      @click="emit('dismiss', props.notification.id)"
    >
      Close
    </button>
  </article>
</template>

<style scoped>
.notification-toast {
  display: grid;
  grid-template-columns: minmax(0, 1fr) auto;
  align-items: center;
  gap: 10px;
  padding: 12px 14px;
  border: 1px solid color-mix(in srgb, var(--toast-color) 28%, transparent);
  border-radius: 18px;
  background: color-mix(in srgb, var(--toast-color) 12%, rgba(255 255 255 / 0.06));
}

.notification-toast[data-tone='success'] {
  --toast-color: var(--success);
}

.notification-toast[data-tone='warning'] {
  --toast-color: var(--warm);
}

.notification-toast[data-tone='danger'] {
  --toast-color: var(--danger);
}

.notification-toast[data-tone='loading'] {
  --toast-color: var(--accent);
}

.notification-message {
  margin: 0;
  color: var(--ink);
  font-size: 0.92rem;
  line-height: 1.4;
}

.notification-dismiss {
  padding: 0;
  border: 0;
  background: none;
  color: var(--ink);
  font-size: 0.8rem;
  font-weight: 700;
  cursor: pointer;
}
</style>