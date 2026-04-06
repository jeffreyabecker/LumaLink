<script setup lang="ts">
import { computed } from 'vue';

import ActionGroup from '@src/components/ActionGroup.vue';
import DraftBadge from '@src/components/DraftBadge.vue';
import type { EffectCatalogEntry, SceneBuiltInLookupDefinition } from '@src/api/generated-client';

import { getSceneValidationDiagnostics, parseSceneTags, serializeSceneTags, type SceneDraft } from '../../composables/useScenes';
import AbstractParameterEditor from './AbstractParameterEditor.vue';
import SceneStageEditor from './SceneStageEditor.vue';

const props = defineProps<{
    draft: SceneDraft;
    mode: 'create' | 'edit' | null;
    effectCatalog: ReadonlyArray<EffectCatalogEntry>;
    builtInLookups: ReadonlyArray<SceneBuiltInLookupDefinition>;
    homepagePosition: number;
    homepageCount: number;
}>();

const emit = defineEmits<{
    patch: [patch: Partial<SceneDraft>];
    save: [];
    delete: [];
    discard: [];
    duplicate: [];
    moveHome: [direction: -1 | 1];
}>();

const diagnostics = computed(() => getSceneValidationDiagnostics(props.draft, props.effectCatalog, props.builtInLookups));
const hasBlockingDiagnostics = computed(() => diagnostics.value.some((diagnostic) => diagnostic.tone === 'danger'));
const canMoveHomeEarlier = computed(() => props.draft.curated && props.homepagePosition > 0);
const canMoveHomeLater = computed(() => props.draft.curated && props.homepagePosition >= 0 && props.homepagePosition + 1 < props.homepageCount);
const summary = computed(() => `${props.draft.stages.length} stage${props.draft.stages.length === 1 ? '' : 's'} · ${props.draft.abstractParameters.length} parameter${props.draft.abstractParameters.length === 1 ? '' : 's'}`);
</script>

<template>
  <section class="scene-editor">
    <header class="scene-editor-header">
      <div class="scene-editor-heading">
        <p class="scene-editor-kicker">Scene editor</p>
        <h2>{{ mode === 'create' ? 'Create scene' : draft.displayName || draft.id }}</h2>
        <p class="scene-editor-summary">{{ summary }}</p>
      </div>

      <div class="scene-editor-status">
        <DraftBadge :mode="mode" />
      </div>
    </header>

    <div class="scene-top-grid">
      <label class="field">
        <span>Display name</span>
        <input :value="draft.displayName" type="text" @input="emit('patch', { displayName: ($event.target as HTMLInputElement).value })">
      </label>

      <label class="field">
        <span>Tags</span>
        <input :value="serializeSceneTags(draft.tags)" type="text" @input="emit('patch', { tags: parseSceneTags(($event.target as HTMLInputElement).value) })">
      </label>
    </div>

    <label class="field">
      <span>Description</span>
      <textarea :value="draft.description" rows="4" @input="emit('patch', { description: ($event.target as HTMLTextAreaElement).value })" />
    </label>

    <label class="field field-checkbox">
      <span>Available on home</span>
      <input :checked="draft.curated" type="checkbox" @change="emit('patch', { curated: ($event.target as HTMLInputElement).checked })">
    </label>

    <div v-if="draft.curated" class="scene-home-order">
      <div class="scene-home-order-copy">
        <p class="scene-home-order-kicker">Home screen order</p>
        <strong>Position {{ homepagePosition + 1 }} of {{ homepageCount }}</strong>
      </div>

      <ActionGroup>
        <button type="button" class="editor-action" :disabled="!canMoveHomeEarlier" @click="emit('moveHome', -1)">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5" />
              <path d="M4.75 6.5 8 3.25 11.25 6.5" />
            </svg>
          </span>
          <span>Move Earlier</span>
        </button>
        <button type="button" class="editor-action" :disabled="!canMoveHomeLater" @click="emit('moveHome', 1)">
          <span class="button-icon" aria-hidden="true">
            <svg viewBox="0 0 16 16" focusable="false">
              <path d="M8 3.25v9.5" />
              <path d="M4.75 9.5 8 12.75 11.25 9.5" />
            </svg>
          </span>
          <span>Move Later</span>
        </button>
      </ActionGroup>
    </div>

    <section class="scene-diagnostics" :data-has-errors="hasBlockingDiagnostics">
      <div class="section-copy">
        <p class="section-kicker">Validation</p>
        <h3>Diagnostics</h3>
      </div>

      <p v-if="diagnostics.length === 0" class="scene-empty-copy">No validation issues detected.</p>

      <div v-else class="diagnostic-list">
        <article v-for="diagnostic in diagnostics" :key="diagnostic.id" class="diagnostic-card" :data-tone="diagnostic.tone">
          <strong>{{ diagnostic.message }}</strong>
          <p>{{ diagnostic.note }}</p>
        </article>
      </div>
    </section>

    <AbstractParameterEditor :parameters="draft.abstractParameters" :built-in-lookups="builtInLookups" @update="emit('patch', { abstractParameters: $event })" />

    <SceneStageEditor :stages="draft.stages" :effect-catalog="effectCatalog" :abstract-parameters="draft.abstractParameters" @update="emit('patch', { stages: $event })" />

    <ActionGroup>
      <button type="button" class="editor-action editor-action-primary" :disabled="hasBlockingDiagnostics" @click="emit('save')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M3 12.5h10" />
            <path d="M4 3.5h6.5L13 6v6.5H4z" />
            <path d="M6 3.5v3h4v-3" />
          </svg>
        </span>
        <span>Save</span>
      </button>
      <button type="button" class="editor-action" @click="emit('duplicate')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <rect x="5.25" y="5.25" width="7.5" height="7.5" rx="1.2" />
            <path d="M3.25 10.75v-7.5A1.25 1.25 0 0 1 4.5 2h7.25" />
          </svg>
        </span>
        <span>Duplicate</span>
      </button>
      <button type="button" class="editor-action" @click="emit('discard')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M13 8A5 5 0 1 1 8 3" />
            <path d="M8 1.75v2.5h2.5" />
          </svg>
        </span>
        <span>Reset</span>
      </button>
      <button v-if="mode === 'edit'" type="button" class="editor-action editor-action-danger" @click="emit('delete')">
        <span class="button-icon" aria-hidden="true">
          <svg viewBox="0 0 16 16" focusable="false">
            <path d="M3.5 4.5h9" />
            <path d="M6 2.75h4" />
            <path d="M5 4.5v8h6v-8" />
            <path d="M6.75 6.5v4" />
            <path d="M9.25 6.5v4" />
          </svg>
        </span>
        <span>Delete</span>
      </button>
    </ActionGroup>
  </section>
</template>

<style scoped>
.scene-editor,
.scene-editor-heading,
.scene-editor-status,
.scene-diagnostics,
.field,
.scene-home-order,
.scene-home-order-copy,
.diagnostic-list {
  display: grid;
  gap: 12px;
}

.scene-editor {
  padding: 22px;
  border: 1px solid var(--line);
  border-radius: var(--radius);
  background: rgba(255 255 255 / 0.05);
}

.scene-editor-header,
.scene-top-grid,
.editor-action {
  display: flex;
}

.scene-editor-header {
  align-items: start;
  justify-content: space-between;
  gap: 12px;
}

.scene-top-grid {
  gap: 12px;
}

.scene-top-grid .field {
  flex: 1 1 0;
}

.scene-editor-kicker,
.scene-editor-heading h2,
.scene-editor-summary,
.field span,
.section-kicker,
.section-copy h3,
.scene-empty-copy,
.diagnostic-card p,
.scene-home-order-kicker {
  margin: 0;
}

.scene-editor-kicker,
.section-kicker,
.scene-home-order-kicker {
  color: var(--accent);
  font-size: 0.76rem;
  font-weight: 700;
  letter-spacing: 0.08em;
  text-transform: uppercase;
}

.scene-editor-summary,
.scene-empty-copy,
.diagnostic-card p {
  color: var(--muted);
}

.field input,
.field textarea,
.editor-action {
  min-height: 38px;
}

.field input,
.field textarea {
  width: 100%;
  padding: 12px;
  border: 1px solid var(--line);
  border-radius: 12px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  resize: vertical;
}

.field-checkbox {
  grid-template-columns: 1fr auto;
  align-items: center;
}

.field-checkbox input {
  width: auto;
  min-height: auto;
}

.scene-home-order {
  padding: 16px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.scene-diagnostics {
  padding: 16px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 16px;
  background: rgba(255 255 255 / 0.03);
}

.diagnostic-card {
  display: grid;
  gap: 6px;
  padding: 12px;
  border: 1px solid color-mix(in srgb, var(--line) 90%, transparent);
  border-radius: 14px;
  background: rgba(255 255 255 / 0.02);
}

.diagnostic-card[data-tone='danger'] {
  border-color: color-mix(in srgb, var(--danger) 45%, var(--line));
}

.diagnostic-card[data-tone='warning'] {
  border-color: color-mix(in srgb, var(--warm) 45%, var(--line));
}

.editor-action {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 10px;
  padding: 0 14px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  font-weight: 700;
}

.editor-action-primary {
  border-color: color-mix(in srgb, var(--accent) 48%, var(--line));
}

.editor-action-danger {
  border-color: color-mix(in srgb, var(--danger) 48%, var(--line));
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

@media (max-width: 720px) {
  .scene-editor-header,
  .scene-top-grid {
    display: grid;
  }
}
</style>