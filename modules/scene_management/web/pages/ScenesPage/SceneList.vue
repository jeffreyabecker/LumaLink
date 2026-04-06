<script setup lang="ts">
import { computed, ref } from 'vue';

import type { SceneDefinitionRecord } from '@src/api/generated-client';

import type { SceneVisibilityFilter } from '../../composables/useScenes';

const props = defineProps<{
    scenes: ReadonlyArray<SceneDefinitionRecord>;
    homepageSceneIds: ReadonlyArray<string>;
    selectedKey: string | null;
    selectedVisibilityFilter: SceneVisibilityFilter;
}>();

const emit = defineEmits<{
    select: [key: string];
    setVisibilityFilter: [filter: SceneVisibilityFilter];
    reorderHome: [key: string, toIndex: number];
    create: [];
}>();

const visibilityFilterOptions = [
    { label: 'Curated', value: 'curated' },
    { label: 'Hidden', value: 'hidden' },
    { label: 'All', value: 'all' },
] as const;

const draggedSceneId = ref<string | null>(null);

function isCurated(id: string)
{
    return props.homepageSceneIds.includes(id);
}

function homepagePosition(id: string)
{
    const index = props.homepageSceneIds.indexOf(id);
    return index >= 0 ? index : Number.MAX_SAFE_INTEGER;
}

function matchesVisibilityFilter(id: string)
{
    if (props.selectedVisibilityFilter === 'all')
    {
        return true;
    }

    const curated = isCurated(id);
    return props.selectedVisibilityFilter === 'curated' ? curated : !curated;
}

function compareSceneNames(left: SceneDefinitionRecord, right: SceneDefinitionRecord)
{
    return left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id);
}

function compareSceneOrder(left: SceneDefinitionRecord, right: SceneDefinitionRecord)
{
    const leftCurated = isCurated(left.id);
    const rightCurated = isCurated(right.id);

    if (leftCurated && rightCurated)
    {
        return homepagePosition(left.id) - homepagePosition(right.id) || compareSceneNames(left, right);
    }

    if (leftCurated !== rightCurated)
    {
        return leftCurated ? -1 : 1;
    }

    return compareSceneNames(left, right);
}

const visibleScenes = computed(() => props.scenes.filter((scene) => matchesVisibilityFilter(scene.id)).sort(compareSceneOrder));

const emptyMessage = computed(() => {
    if (props.selectedVisibilityFilter === 'curated')
    {
        return 'No curated scenes yet.';
    }

    if (props.selectedVisibilityFilter === 'hidden')
    {
        return 'No hidden scenes match the current filter.';
    }

    return 'No scenes have been saved yet.';
});

function handleSceneDragStart(id: string, event: DragEvent)
{
    if (!isCurated(id))
    {
        return;
    }

    event.dataTransfer?.setData('text/plain', id);
    if (event.dataTransfer)
    {
        event.dataTransfer.effectAllowed = 'move';
    }

    draggedSceneId.value = id;
}

function handleSceneDrop(targetId: string)
{
    if (!draggedSceneId.value || !isCurated(targetId))
    {
        return;
    }

    const targetIndex = props.homepageSceneIds.indexOf(targetId);
    if (targetIndex >= 0)
    {
        emit('reorderHome', draggedSceneId.value, targetIndex);
    }

    draggedSceneId.value = null;
}

function handleSceneDragEnd()
{
    draggedSceneId.value = null;
}
</script>

<template>
  <section class="scene-list">
    <header class="scene-list-header">
      <div>
        <p class="scene-list-kicker">Tools</p>
        <h2 class="scene-list-title">Scenes</h2>
      </div>

      <button type="button" class="scene-list-create" @click="emit('create')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M8 3.25v9.5M3.25 8h9.5" />
          </svg>
        </span>
        <span>Add Scene</span>
      </button>
    </header>

    <div class="scene-visibility-tabs" role="group" aria-label="Scene visibility filters">
      <button
        v-for="option in visibilityFilterOptions"
        :key="option.value"
        type="button"
        class="scene-tab"
        :data-active="selectedVisibilityFilter === option.value"
        @click="emit('setVisibilityFilter', option.value)"
      >
        {{ option.label }}
      </button>
    </div>

    <p v-if="visibleScenes.length === 0" class="scene-list-empty">{{ emptyMessage }}</p>

    <div v-else class="scene-items">
      <button
        v-for="scene in visibleScenes"
        :key="scene.id"
        type="button"
        class="scene-card"
        :data-selected="scene.id === selectedKey"
        :data-dragging="draggedSceneId === scene.id"
        @click="emit('select', scene.id)"
        @dragover.prevent="isCurated(scene.id)"
        @drop.prevent="handleSceneDrop(scene.id)"
      >
        <div class="scene-card-topline">
          <div class="scene-card-copy">
            <div class="scene-card-heading">
              <h3>{{ scene.displayName }}</h3>
              <span v-if="isCurated(scene.id)" class="scene-curated">Featured</span>
            </div>
            <p>{{ scene.description || 'No description yet.' }}</p>
          </div>

          <div class="scene-card-meta">
            <span
              v-if="isCurated(scene.id)"
              class="scene-drag-handle"
              draggable="true"
              aria-label="Drag to reorder homepage scene"
              title="Drag to reorder homepage scene"
              @dragstart.stop="handleSceneDragStart(scene.id, $event)"
              @dragend.stop="handleSceneDragEnd"
            >
              <span class="button-icon" aria-hidden="true">
                <svg viewBox="0 0 16 16" focusable="false">
                  <path d="M5.25 3.5h.01M5.25 8h.01M5.25 12.5h.01M10.75 3.5h.01M10.75 8h.01M10.75 12.5h.01" />
                </svg>
              </span>
            </span>
            <span v-if="isCurated(scene.id)" class="scene-home-position">#{{ props.homepageSceneIds.indexOf(scene.id) + 1 }}</span>
            <span class="scene-stage-count">{{ scene.stages.length }} stage{{ scene.stages.length === 1 ? '' : 's' }}</span>
          </div>
        </div>

        <div v-if="scene.tags.length > 0" class="scene-tags">
          <span v-for="tag in scene.tags" :key="`${scene.id}-${tag}`" class="scene-tag">{{ tag }}</span>
        </div>
      </button>
    </div>
  </section>
</template>

<style scoped>
.scene-list {
  display: grid;
  gap: 14px;
}

.scene-items {
  display: grid;
  gap: 10px;
}

.scene-list-header,
.scene-card-topline,
.scene-card-heading,
.scene-card-meta,
.scene-visibility-tabs,
.scene-tags {
  display: flex;
}

.scene-list-header,
.scene-card-topline {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.scene-card-heading,
.scene-card-meta,
.scene-visibility-tabs,
.scene-tags {
  gap: 10px;
  flex-wrap: wrap;
}

.scene-list-kicker,
.scene-list-title,
.scene-list-empty,
.scene-card h3,
.scene-card p {
  margin: 0;
}

.scene-list-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.scene-list-title {
  font-size: clamp(1.4rem, 2.3vw, 2rem);
}

.scene-tab,
.scene-list-create,
.scene-card {
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.04);
  color: var(--ink);
}

.scene-tab,
.scene-list-create {
  min-height: 38px;
  padding: 0 14px;
  font-weight: 700;
}

.scene-list-create,
.scene-drag-handle {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 10px;
}

.scene-card {
  display: grid;
  gap: 12px;
  padding: 16px;
  text-align: left;
}

.scene-card[data-selected='true'] {
  border-color: color-mix(in srgb, var(--accent) 52%, var(--line));
  box-shadow: 0 0 0 1px color-mix(in srgb, var(--accent) 30%, transparent);
}

.scene-card[data-dragging='true'] {
  opacity: 0.7;
}

.scene-card-copy {
  display: grid;
  gap: 6px;
}

.scene-card p,
.scene-list-empty {
  color: var(--muted);
}

.scene-curated,
.scene-home-position,
.scene-stage-count,
.scene-tag {
  display: inline-flex;
  align-items: center;
  min-height: 26px;
  padding: 0 10px;
  border-radius: 999px;
  font-size: 0.75rem;
  font-weight: 700;
}

.scene-curated {
  background: color-mix(in srgb, var(--success) 30%, rgba(255 255 255 / 0.1));
  color: #09150d;
}

.scene-home-position,
.scene-stage-count,
.scene-tag {
  background: rgba(255 255 255 / 0.08);
}

.scene-drag-handle {
  min-width: 38px;
  min-height: 38px;
  border: 1px solid var(--line);
  border-radius: 12px;
  cursor: grab;
}

.scene-drag-handle:active {
  cursor: grabbing;
}

.scene-tab[data-active='true'] {
  border-color: color-mix(in srgb, var(--accent) 50%, var(--line));
  background: rgba(255 255 255 / 0.12);
}

.button-icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 18px;
  height: 18px;
}

.button-icon svg {
  width: 16px;
  height: 16px;
  fill: none;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.6;
}
</style>