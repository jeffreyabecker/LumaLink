<script setup lang="ts">
import { RouterLink } from 'vue-router';

defineProps<{
  title: string;
  summary: string;
  showSummary: boolean;
  menuExpanded: boolean;
}>();

const emit = defineEmits<{
  toggleMenu: [];
}>();
</script>

<template>
  <header class="app-header">
    <div class="header-top-row">
      <div class="header-copy">
        <p class="header-kicker">PicoLED shell</p>
        <h1 class="header-title">{{ title }}</h1>
        <p v-if="showSummary" class="header-summary">{{ summary }}</p>
      </div>

      <div class="header-actions">
        <RouterLink class="header-link" to="/settings">Settings</RouterLink>
        <button
          class="menu-button"
          type="button"
          :aria-expanded="menuExpanded"
          aria-label="Toggle navigation menu"
          @click="emit('toggleMenu')"
        >
          Menu
        </button>
      </div>
    </div>

    <div v-if="$slots.default" class="header-strip-slot">
      <slot />
    </div>
  </header>
</template>

<style scoped>
.app-header {
  display: grid;
  align-content: start;
  gap: 6px;
  padding: 10px 14px;
  border: 1px solid var(--line);
  border-radius: calc(var(--radius) + 2px);
  background:
    linear-gradient(135deg, rgba(110 193 228 / 0.16), transparent 42%),
    linear-gradient(180deg, rgba(255 255 255 / 0.08), rgba(255 255 255 / 0.04));
}

.header-top-row {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  gap: 10px;
}

.header-copy {
  min-width: 0;
  display: grid;
  gap: 2px;
}

.header-kicker {
  margin: 0;
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.14em;
  text-transform: uppercase;
}

.header-title {
  margin: 0;
  font-size: clamp(1.25rem, 2.2vw, 1.8rem);
  line-height: 0.92;
}

.header-summary {
  margin: 0;
  color: var(--muted);
  max-width: 42ch;
  font-size: 0.82rem;
  line-height: 1.2;
}

.header-actions {
  display: flex;
  flex-wrap: wrap;
  justify-content: flex-end;
  gap: 8px;
}

.header-link,
.menu-button {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-height: 32px;
  padding: 0 10px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  text-decoration: none;
  font-weight: 600;
}

.header-strip-slot {
  min-width: 0;
}

.menu-button {
  cursor: pointer;
}

@media (max-width: 720px) {
  .app-header {
    padding: 10px 10px 8px;
  }

  .header-top-row {
    align-items: center;
  }

  .header-link {
    display: none;
  }
}
</style>