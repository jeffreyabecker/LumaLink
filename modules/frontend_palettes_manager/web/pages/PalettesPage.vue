<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';
import PrimaryDetailLayout from '@src/components/PrimaryDetailLayout.vue';
import { useBreakpoint } from '@shell/composables/useBreakpoint';

import { usePalettes } from '../composables/usePalettes';
import PaletteEditor from './PalettesPage/PaletteEditor.vue';
import PaletteList from './PalettesPage/PaletteList.vue';
import PaletteViewer from './PalettesPage/PaletteViewer.vue';

const breakpoint = useBreakpoint();
const phoneDetailVisible = ref(false);

const {
    savedPalettes,
    builtinPalettes,
    homepagePaletteIds,
    status,
    error,
    selectedKey,
    selectedFilters,
    selectedVisibilityFilter,
    selectedSavedPalette,
    selectedBuiltinPalette,
    draft,
    draftMode,
    load,
    save,
    remove,
    select,
    toggleFilter,
    setVisibilityFilter,
    startCreate,
    discard,
    patchDraft,
    duplicate,
    toggleCuration,
    moveHomepagePalette,
    reorderHomepagePalette,
    homepagePosition,
    isCurated,
} = usePalettes();

const activePanel = computed(() => breakpoint.isPhone.value ? (phoneDetailVisible.value ? 'detail' : 'primary') : 'primary');
const showBackButton = computed(() => breakpoint.isPhone.value && phoneDetailVisible.value);
const detailLabel = computed(() => {
    if (draftMode.value === 'create')
    {
        return 'Create palette';
    }

    if (selectedBuiltinPalette.value)
    {
        return selectedBuiltinPalette.value.displayName;
    }

    return selectedSavedPalette.value ? `Edit ${selectedSavedPalette.value.displayName}` : 'Palette details';
});

watch([draft, selectedBuiltinPalette], ([nextDraft, nextBuiltin]) => {
    if (!breakpoint.isPhone.value)
    {
        return;
    }

    phoneDetailVisible.value = Boolean(nextDraft || nextBuiltin);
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
    if (draft.value)
    {
        startCreate({
            displayName: draft.value.displayName ? `${draft.value.displayName} Copy` : '',
            stops: draft.value.stops.map((stop) => ({ ...stop })),
            curated: false,
        });
    }
    else
    {
        duplicate();
    }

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

  await moveHomepagePalette(selectedKey.value, direction);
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
      <EmptyState v-if="status === 'loading' && savedPalettes.length === 0 && builtinPalettes.length === 0" status="loading" message="Loading palettes" />

      <EmptyState v-else-if="status === 'error' && savedPalettes.length === 0 && builtinPalettes.length === 0" status="error" message="Unable to load palettes" :error="error || undefined">
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <PaletteList
        v-else
        :saved-palettes="savedPalettes"
        :builtin-palettes="builtinPalettes"
        :homepage-palette-ids="homepagePaletteIds"
        :selected-key="selectedKey"
        :selected-filters="selectedFilters"
        :selected-visibility-filter="selectedVisibilityFilter"
        @select="handleSelect"
        @toggle-filter="toggleFilter"
        @set-visibility-filter="setVisibilityFilter"
        @reorder-home="reorderHomepagePalette"
        @create="handleCreate"
      />
    </template>

    <template #detail>
      <PaletteEditor
        v-if="draft"
        :draft="draft"
        :mode="draftMode"
        :homepage-position="selectedKey ? homepagePosition(selectedKey) : -1"
        :homepage-count="homepagePaletteIds.length"
        @patch="patchDraft"
        @save="save"
        @delete="handleRemove"
        @discard="discard"
        @duplicate="handleDuplicate"
        @move-home="handleMoveHomepage"
      />

      <PaletteViewer
        v-else-if="selectedBuiltinPalette"
        :palette="selectedBuiltinPalette"
        :curated="isCurated(selectedBuiltinPalette.id)"
        :homepage-position="homepagePosition(selectedBuiltinPalette.id)"
        :homepage-count="homepagePaletteIds.length"
        @duplicate="handleDuplicate"
        @toggle-curation="toggleCuration(selectedBuiltinPalette.id, $event)"
        @move-home="handleMoveHomepage"
      />

      <EmptyState v-else-if="status === 'error'" status="error" message="Unable to load palette details" :error="error || undefined">
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <EmptyState
        v-else
        :status="status === 'loading' ? 'loading' : 'empty'"
        :message="status === 'loading' ? 'Loading palette details' : 'Select a palette to view or edit, or create a new saved palette.'"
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