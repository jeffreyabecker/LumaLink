<script setup lang="ts">
withDefaults(defineProps<{
    activePanel?: 'primary' | 'detail';
    detailLabel?: string;
    showBackButton?: boolean;
}>(), {
    activePanel: 'primary',
    detailLabel: '',
    showBackButton: false,
});

const emit = defineEmits<{
    back: [];
}>();
</script>

<template>
  <section class="primary-detail-layout">
    <div class="primary-detail-primary" :data-hidden-on-phone="activePanel === 'detail'">
      <slot name="primary" />
    </div>

    <div class="primary-detail-detail" :data-hidden-on-phone="activePanel === 'primary'">
      <header v-if="showBackButton || detailLabel || $slots['detail-header']" class="primary-detail-detail-header">
        <button
          v-if="showBackButton"
          type="button"
          class="primary-detail-back"
          aria-label="Back to list"
          @click="emit('back')"
        >
          Back
        </button>

        <div v-if="detailLabel" class="primary-detail-detail-copy">
          <p class="primary-detail-detail-label">{{ detailLabel }}</p>
        </div>

        <slot name="detail-header" />
      </header>

      <slot name="detail" />
    </div>
  </section>
</template>

<style scoped>
.primary-detail-layout {
  display: grid;
  grid-template-columns: minmax(280px, 360px) minmax(0, 1fr);
  gap: 18px;
  align-items: start;
}

.primary-detail-primary,
.primary-detail-detail {
  min-width: 0;
  display: grid;
  gap: 16px;
}

.primary-detail-detail-header {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
}

.primary-detail-back {
  min-height: 34px;
  padding: 0 12px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  font-weight: 600;
  cursor: pointer;
}

.primary-detail-detail-copy {
  min-width: 0;
}

.primary-detail-detail-label {
  margin: 0;
  color: var(--muted);
  font-size: 0.82rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

@media (max-width: 1024px) {
  .primary-detail-layout {
    grid-template-columns: minmax(0, 1fr);
  }
}

@media (max-width: 720px) {
  .primary-detail-layout {
    gap: 14px;
  }

  .primary-detail-primary[data-hidden-on-phone='true'],
  .primary-detail-detail[data-hidden-on-phone='true'] {
    display: none;
  }
}
</style>