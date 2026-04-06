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
    <div class="header-top-row">
      <div class="header-copy">
        <p class="header-kicker">PicoLED shell</p>
        <h1 class="header-title">{{ title }}</h1>
        <p v-if="showSummary" class="header-summary">{{ summary }}</p>
      </div>

      <div class="header-actions">
        <button
          class="menu-button"
          type="button"
          :aria-expanded="menuExpanded"
          aria-label="Toggle navigation menu"
          @click="emit('toggleMenu')"
        >
          <span class="menu-button-icon" aria-hidden="true">
            <svg viewBox="0 0 20 20" focusable="false">
              <path d="M3.5 5.5h13" />
              <path d="M3.5 10h13" />
              <path d="M3.5 14.5h13" />
            </svg>
          </span>
          <span class="sr-only">Menu</span>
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

.menu-button {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-height: 32px;
  min-width: 32px;
  padding: 0 8px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  font-weight: 600;
}

.header-strip-slot {
  min-width: 0;
}

.menu-button {
  cursor: pointer;
}

.menu-button-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 18px;
  height: 18px;
}

.menu-button-icon svg {
  width: 18px;
  height: 18px;
  fill: none;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.8;
}

.sr-only {
  position: absolute;
  width: 1px;
  height: 1px;
  padding: 0;
  margin: -1px;
  overflow: hidden;
  clip: rect(0, 0, 0, 0);
  white-space: nowrap;
  border: 0;
}

@media (max-width: 720px) {
  .app-header {
    padding: 10px 10px 8px;
  }

  .header-top-row {
    align-items: center;
  }
}
</style>