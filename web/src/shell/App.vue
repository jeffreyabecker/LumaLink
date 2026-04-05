<script setup lang="ts">
</script>

<template>
  <div class="phase-zero-shell">
    <div class="phase-zero-card">
      <p class="phase-zero-eyebrow">PicoLED</p>
      <h1 class="phase-zero-title">Vue Frontend Phase 0</h1>
      <p class="phase-zero-copy">
        Legacy browser code has been cleared. This stub confirms the new Vue + Vite scaffold builds and mounts correctly.
      </p>
    </div>
  </div>
</template>

<style scoped>
.phase-zero-shell {
  min-height: 100vh;
  display: grid;
  place-items: center;
  padding: clamp(24px, 4vw, 48px);
}

.phase-zero-card {
  max-width: 640px;
  display: grid;
  gap: 16px;
  padding: clamp(24px, 4vw, 40px);
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: linear-gradient(180deg, rgba(255 255 255 / 0.08), rgba(255 255 255 / 0.04));
  box-shadow: 0 20px 40px rgba(0 0 0 / 0.28);
}

.phase-zero-eyebrow {
  margin: 0;
  color: var(--accent);
  font-size: 0.85rem;
  letter-spacing: 0.12em;
  text-transform: uppercase;
}

.phase-zero-title {
  margin: 0;
  font-size: clamp(2rem, 5vw, 3.5rem);
  line-height: 1;
}

.phase-zero-copy {
  margin: 0;
  color: var(--muted);
  font-size: 1rem;
  line-height: 1.6;
}
</style>