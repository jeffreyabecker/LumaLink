<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue';

import EmptyState from '@src/components/EmptyState.vue';
import PrimaryDetailLayout from '@src/components/PrimaryDetailLayout.vue';
import { useBreakpoint } from '@shell/composables/useBreakpoint';

import { useOutputs } from '../composables/useOutputs';
import OutputEditor from './OutputsPage/OutputEditor.vue';
import OutputList from './OutputsPage/OutputList.vue';

const breakpoint = useBreakpoint();
const phoneDetailVisible = ref(false);

const {
    outputs,
    capabilities,
    hardware,
    status,
    error,
    selectedKey,
    selectedOutput,
    draft,
    draftMode,
    load,
    save,
    remove,
    select,
    startCreate,
    discard,
    patchDraft,
} = useOutputs();

const activePanel = computed(() => breakpoint.isPhone.value ? (phoneDetailVisible.value ? 'detail' : 'primary') : 'primary');
const showBackButton = computed(() => breakpoint.isPhone.value && phoneDetailVisible.value);
const detailLabel = computed(() => {
    if (draftMode.value === 'create')
    {
        return 'Create output';
    }

    return selectedOutput.value ? `Edit ${selectedOutput.value.title || selectedOutput.value.outputKey}` : 'Output editor';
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
      <EmptyState v-if="status === 'loading' && outputs.length === 0" status="loading" message="Loading outputs" />

      <EmptyState v-else-if="status === 'error' && outputs.length === 0" status="error" message="Unable to load outputs" :error="error || undefined">
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <OutputList
        v-else
        :outputs="outputs"
        :selected-key="selectedKey"
        :capabilities="capabilities"
        :hardware="hardware"
        @select="handleSelect"
        @create="handleStartCreate"
      />
    </template>

    <template #detail>
      <OutputEditor
        v-if="draft"
        :draft="draft"
        :mode="draftMode"
        :capabilities="capabilities"
        :hardware="hardware"
        @patch="patchDraft"
        @save="save"
        @delete="handleRemove"
        @discard="discard"
      />

      <EmptyState
        v-else-if="status === 'error'"
        status="error"
        message="Unable to load output details"
        :error="error || undefined"
      >
        <template #retry>
          <button type="button" class="retry-button" @click="load">Retry</button>
        </template>
      </EmptyState>

      <EmptyState
        v-else
        :status="status === 'loading' ? 'loading' : 'empty'"
        :message="status === 'loading' ? 'Loading output details' : 'Select an output to edit or create a new one.'"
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