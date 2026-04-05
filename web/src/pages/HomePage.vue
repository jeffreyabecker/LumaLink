<template>
  <section class="home-page">
    <div class="hero-card">
      <p class="hero-kicker">Rewrite foundation</p>
      <h2 class="hero-title">Shell chrome is live.</h2>
      <p class="hero-copy">
        The Vue shell now owns navigation, global light controls, runtime status, dock panels, and notification presentation.
      </p>
    </div>

    <div class="info-grid">
      <article class="info-card">
        <h3>Shell</h3>
        <p>Responsive header, control strip, navigation rail, and mobile dock are mounted from the shared shell.</p>
      </article>

      <article class="info-card">
        <h3>Data</h3>
        <p>Runtime and global-light state are hydrated through the generated API client and refreshed by the shell composables.</p>
      </article>

      <article class="info-card">
        <h3>Next</h3>
        <p>Settings pages can now be mounted into the shell one page at a time without rebuilding the chrome for each page.</p>
      </article>
    </div>
  </section>
</template>

<style scoped>
.home-page {
  display: grid;
  gap: 18px;
}

.hero-card,
.info-card {
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.hero-kicker,
.hero-title,
.hero-copy,
.info-card h3,
.info-card p {
  margin: 0;
}

.hero-card {
  display: grid;
  gap: 10px;
  background:
    linear-gradient(135deg, rgba(245 166 35 / 0.13), transparent 45%),
    linear-gradient(180deg, rgba(255 255 255 / 0.08), rgba(255 255 255 / 0.04));
}

.hero-kicker {
  color: var(--warm);
  font-size: 0.78rem;
  font-weight: 700;
  letter-spacing: 0.12em;
  text-transform: uppercase;
}

.hero-title {
  font-size: clamp(1.7rem, 3vw, 2.6rem);
  line-height: 1;
}

.hero-copy,
.info-card p {
  color: var(--muted);
  line-height: 1.6;
}

.info-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 16px;
}

.info-card {
  display: grid;
  gap: 8px;
}

@media (max-width: 1024px) {
  .info-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

@media (max-width: 720px) {
  .info-grid {
    grid-template-columns: minmax(0, 1fr);
  }
}
</style>