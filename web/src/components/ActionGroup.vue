<template>
  <div class="action-group">
    <slot />
  </div>
</template>

<style scoped>
.action-group {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
}

@media (max-width: 720px) {
  .action-group {
    gap: 8px;
  }
}
</style>