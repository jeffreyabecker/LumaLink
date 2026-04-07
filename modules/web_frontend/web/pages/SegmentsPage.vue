<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';
import PrimaryDetailLayout from '@src/components/PrimaryDetailLayout.vue';
import { useBreakpoint } from '@shell/composables/useBreakpoint';

import { useSegments } from '../composables/useSegments';
import SegmentEditor from './SegmentsPage/SegmentEditor.vue';
import SegmentList from './SegmentsPage/SegmentList.vue';

const breakpoint = useBreakpoint();
const phoneDetailVisible = ref(false);

const {
    segments,
    outputs,
    status,
    error,
    selectedKey,
    selectedSegment,
    draft,
    draftMode,
    load,
    save,
    remove,
    setActive,
    select,
    startCreate,
    discard,
    patchDraft,
} = useSegments();

const activePanel = computed(() => breakpoint.isPhone.value ? (phoneDetailVisible.value ? 'detail' : 'primary') : 'primary');
const showBackButton = computed(() => breakpoint.isPhone.value && phoneDetailVisible.value);
const detailLabel = computed(() => {
    if (draftMode.value === 'create')
    {
        return 'Create segment';
    }

    return selectedSegment.value ? `Edit ${selectedSegment.value.segment.title || selectedSegment.value.segment.segmentKey}` : 'Segment editor';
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

function handleStartCreate()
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

async function handleToggleActive(enabled: boolean)
{
    if (!selectedKey.value || draftMode.value === 'create')
    {
        return;
    }

    await setActive(selectedKey.value, enabled);
}

function handleBack()
{
    if (draftMode.value === 'create')
    {
        discard();
    }

    phoneDetailVisible.value = false;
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
      <EmptyState v-if="status === 'loading' && segments.length === 0" status="loading" message="Loading segments" />

      <EmptyState v-else-if="status === 'error' && segments.length === 0" status="error" message="Unable to load segments" :error="error || undefined">
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <SegmentList
        v-else
        :segments="segments"
        :selected-key="selectedKey"
        @select="handleSelect"
        @create="handleStartCreate"
      />
    </template>

    <template #detail>
      <SegmentEditor
        v-if="draft"
        :draft="draft"
        :mode="draftMode"
        :outputs="outputs"
        :active="selectedSegment?.active ?? false"
        @patch="patchDraft"
        @toggle-active="handleToggleActive"
        @save="save"
        @delete="handleRemove"
        @discard="discard"
      />

      <EmptyState
        v-else-if="status === 'error'"
        status="error"
        message="Unable to load segment details"
        :error="error || undefined"
      >
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <EmptyState
        v-else
        :status="status === 'loading' ? 'loading' : 'empty'"
        :message="status === 'loading' ? 'Loading segment details' : 'Select a segment to edit or create a new one.'"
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