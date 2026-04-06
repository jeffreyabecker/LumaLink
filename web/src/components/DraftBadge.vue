<script setup lang="ts">
import { computed } from 'vue';

const props = defineProps<{
    mode: 'create' | 'edit' | null;
}>();

const label = computed(() => {
    if (props.mode === 'create')
    {
        return 'New draft';
    }

    if (props.mode === 'edit')
    {
        return 'Editing';
    }

    return 'Saved';
});

const tone = computed(() => {
    if (props.mode === 'create')
    {
        return 'warning';
    }

    return props.mode === 'edit' ? 'loading' : 'success';
});
</script>

<template>
  <span class="draft-badge" :data-tone="tone">{{ label }}</span>
</template>

<style scoped>
.draft-badge {
  display: inline-flex;
  align-items: center;
  min-height: 28px;
  padding: 0 12px;
  border-radius: 999px;
  font-size: 0.78rem;
  font-weight: 700;
  letter-spacing: 0.06em;
  text-transform: uppercase;
}

.draft-badge[data-tone='success'] {
  background: color-mix(in srgb, var(--success) 30%, rgba(255 255 255 / 0.08));
  color: #09150d;
}

.draft-badge[data-tone='warning'] {
  background: color-mix(in srgb, var(--warm) 35%, rgba(255 255 255 / 0.08));
  color: #1e1203;
}

.draft-badge[data-tone='loading'] {
  background: rgba(255 255 255 / 0.12);
  color: var(--ink);
}
</style>