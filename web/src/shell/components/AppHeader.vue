<script setup lang="ts">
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
    <div class="header-copy">
      <p class="header-kicker">PicoLED shell</p>
      <h1 class="header-title">{{ title }}</h1>
      <p v-if="showSummary" class="header-summary">{{ summary }}</p>
    </div>

    <div class="header-actions">
      <a class="header-link" href="/settings/">Settings</a>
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
  </header>
</template>

<style scoped>
.app-header {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  gap: 18px;
  padding: 22px 24px;
  border: 1px solid var(--line);
  border-radius: calc(var(--radius) + 2px);
  background:
    linear-gradient(135deg, rgba(110 193 228 / 0.16), transparent 42%),
    linear-gradient(180deg, rgba(255 255 255 / 0.08), rgba(255 255 255 / 0.04));
}

.header-copy {
  min-width: 0;
  display: grid;
  gap: 6px;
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
  font-size: clamp(1.8rem, 3vw, 2.7rem);
  line-height: 0.95;
}

.header-summary {
  margin: 0;
  color: var(--muted);
  max-width: 42ch;
  font-size: 0.95rem;
  line-height: 1.4;
}

.header-actions {
  display: flex;
  flex-wrap: wrap;
  justify-content: flex-end;
  gap: 10px;
}

.header-link,
.menu-button {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-height: 42px;
  padding: 0 14px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  text-decoration: none;
  font-weight: 600;
}

.menu-button {
  cursor: pointer;
}

@media (max-width: 720px) {
  .app-header {
    align-items: center;
    padding: 18px 18px 16px;
  }

  .header-actions {
    width: auto;
  }

  .header-link {
    display: none;
  }
}
</style>