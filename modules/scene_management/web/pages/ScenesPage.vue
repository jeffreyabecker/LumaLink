<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';
import PrimaryDetailLayout from '@src/components/PrimaryDetailLayout.vue';
import { useBreakpoint } from '@shell/composables/useBreakpoint';

import { useScenes } from '../composables/useScenes';
import SceneEditor from './ScenesPage/SceneEditor.vue';
import SceneList from './ScenesPage/SceneList.vue';

const breakpoint = useBreakpoint();
const phoneDetailVisible = ref(false);

const {
    scenes,
    effectCatalog,
    builtInLookups,
    homepageSceneIds,
    status,
    error,
    selectedKey,
    selectedVisibilityFilter,
    draft,
    draftMode,
    selectedScene,
    load,
    save,
    remove,
    select,
    startCreate,
    discard,
    patchDraft,
    duplicate,
    setVisibilityFilter,
    reorderHomepageScene,
    moveHomepageScene,
    homepagePosition,
} = useScenes();

const activePanel = computed(() => breakpoint.isPhone.value ? (phoneDetailVisible.value ? 'detail' : 'primary') : 'primary');
const showBackButton = computed(() => breakpoint.isPhone.value && phoneDetailVisible.value);
const detailLabel = computed(() => {
    if (draftMode.value === 'create')
    {
        return 'Create scene';
    }

    return selectedScene.value ? `Edit ${selectedScene.value.displayName}` : 'Scene details';
});

watch(draft, (nextDraft) => {
    if (!breakpoint.isPhone.value)
    {
        return;
    }

    phoneDetailVisible.value = Boolean(nextDraft);
});

function handleSelect(key: string)
{
    select(key);
    if (breakpoint.isPhone.value)
    {
        phoneDetailVisible.value = true;
    }
}

function handleCreate()
{
    startCreate();
    if (breakpoint.isPhone.value)
    {
        phoneDetailVisible.value = true;
    }
}

async function handleRemove()
{
    if (!selectedKey.value)
    {
        return;
    }

    await remove(selectedKey.value);
    if (breakpoint.isPhone.value)
    {
        phoneDetailVisible.value = false;
    }
}

function handleDuplicate()
{
    duplicate();
    if (breakpoint.isPhone.value)
    {
        phoneDetailVisible.value = true;
    }
}

function handleBack()
{
    if (draftMode.value === 'create')
    {
        discard();
    }

    phoneDetailVisible.value = false;
}

async function handleMoveHomepage(direction: -1 | 1)
{
    if (!selectedKey.value)
    {
        return;
    }

    await moveHomepageScene(selectedKey.value, direction);
}

onMounted(() => {
    void load();
});
</script>

<template>
  <PrimaryDetailLayout
    :active-panel="activePanel"
    :detail-label="detailLabel"
    :show-back-button="showBackButton"
    @back="handleBack"
  >
    <template #primary>
      <EmptyState v-if="status === 'loading' && scenes.length === 0" status="loading" message="Loading scenes" />

      <EmptyState v-else-if="status === 'error' && scenes.length === 0" status="error" message="Unable to load scenes" :error="error || undefined">
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <SceneList
        v-else
        :scenes="scenes"
        :homepage-scene-ids="homepageSceneIds"
        :selected-key="selectedKey"
        :selected-visibility-filter="selectedVisibilityFilter"
        @select="handleSelect"
        @set-visibility-filter="setVisibilityFilter"
        @reorder-home="reorderHomepageScene"
        @create="handleCreate"
      />
    </template>

    <template #detail>
      <SceneEditor
        v-if="draft"
        :draft="draft"
        :mode="draftMode"
        :effect-catalog="effectCatalog"
        :built-in-lookups="builtInLookups"
        :homepage-position="selectedKey ? homepagePosition(selectedKey) : -1"
        :homepage-count="homepageSceneIds.length"
        @patch="patchDraft"
        @save="save"
        @delete="handleRemove"
        @discard="discard"
        @duplicate="handleDuplicate"
        @move-home="handleMoveHomepage"
      />

      <EmptyState v-else-if="status === 'error'" status="error" message="Unable to load scene details" :error="error || undefined">
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <EmptyState
        v-else
        :status="status === 'loading' ? 'loading' : 'empty'"
        :message="status === 'loading' ? 'Loading scene details' : 'Select a scene to edit or create a new one.'"
      />
    </template>
  </PrimaryDetailLayout>
</template>

<style scoped>
.retry-button {
  min-height: 38px;
  padding: 0 14px;
  border: 1px solid var(--line);
  border-radius: 999px;
  background: rgba(255 255 255 / 0.05);
  color: var(--ink);
  font-weight: 700;
}
</style>