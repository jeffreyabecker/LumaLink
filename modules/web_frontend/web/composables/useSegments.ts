import { computed, ref } from 'vue';

import type { OutputDefinition, SegmentDefinition, SegmentRun, SegmentsOverviewItem } from '@src/api/generated-client';
import { useApiClient } from '@src/composables/useApiClient';
import { usePageData } from '@src/composables/usePageData';

export interface SegmentDraft
{
    segmentKey: string;
    title: string;
    runs: Array<SegmentRun>;
    showOnHome: boolean;
}

export type SegmentDraftMode = 'create' | 'edit' | null;

function cloneRun(run: SegmentRun): SegmentRun
{
    return {
        outputKey: run.outputKey,
        pixelStart: run.pixelStart,
        pixelLength: run.pixelLength,
    };
}

function cloneDraft(draft: SegmentDraft): SegmentDraft
{
    return {
        ...draft,
        runs: draft.runs.map(cloneRun),
    };
}

function createEmptyRun(outputs: ReadonlyArray<OutputDefinition>): SegmentRun
{
    return {
        outputKey: outputs[0]?.outputKey ?? '',
        pixelStart: 0,
        pixelLength: 1,
    };
}

function normalizeRun(run: SegmentRun): SegmentRun
{
    return {
        outputKey: run.outputKey,
        pixelStart: Math.max(0, Number(run.pixelStart || 0)),
        pixelLength: Math.max(1, Number(run.pixelLength || 1)),
    };
}

export function createSegmentDraft(outputs: ReadonlyArray<OutputDefinition>, source?: SegmentsOverviewItem | null): SegmentDraft
{
    if (!source)
    {
        return {
            segmentKey: '',
            title: '',
            runs: [createEmptyRun(outputs)],
            showOnHome: false,
        };
    }

    return {
        segmentKey: source.segment.segmentKey,
        title: source.segment.title,
        runs: source.segment.runs.map(cloneRun),
        showOnHome: source.active,
    };
}

export function describeSegmentRuns(runs: ReadonlyArray<SegmentRun>)
{
    if (runs.length === 0)
    {
        return 'No output runs yet';
    }

    return runs.map((run) => `${run.outputKey || 'unbound'} · ${run.pixelLength} px @ ${run.pixelStart}`).join(' · ');
}

export function getSegmentPixelCoverage(runs: ReadonlyArray<SegmentRun>)
{
    return runs.reduce((total, run) => total + Math.max(0, Number(run.pixelLength || 0)), 0);
}

export function getSegmentRunOverlapError(runs: ReadonlyArray<SegmentRun>)
{
    const normalizedRuns = runs
        .map((run) => ({
            outputKey: run.outputKey.trim(),
            pixelStart: Math.max(0, Number(run.pixelStart || 0)),
            pixelLength: Math.max(1, Number(run.pixelLength || 1)),
        }))
        .filter((run) => run.outputKey);

    const runsByOutput = new Map<string, Array<{ outputKey: string; pixelStart: number; pixelLength: number }>>();
    for (const run of normalizedRuns)
    {
        const outputRuns = runsByOutput.get(run.outputKey) ?? [];
        outputRuns.push(run);
        runsByOutput.set(run.outputKey, outputRuns);
    }

    for (const [outputKey, outputRuns] of runsByOutput)
    {
        outputRuns.sort((left, right) => left.pixelStart - right.pixelStart || left.pixelLength - right.pixelLength);

        for (let index = 1; index < outputRuns.length; index += 1)
        {
            const previousRun = outputRuns[index - 1]!;
            const currentRun = outputRuns[index]!;
            const previousEnd = previousRun.pixelStart + previousRun.pixelLength;
            if (currentRun.pixelStart < previousEnd)
            {
                return `Runs on ${outputKey} cannot overlap within the same segment.`;
            }
        }
    }

    return null;
}

export function useSegments()
{
    const segments = ref<Array<SegmentsOverviewItem>>([]);
    const outputs = ref<Array<OutputDefinition>>([]);
    const selectedKey = ref<string | null>(null);
    const draft = ref<SegmentDraft | null>(null);
    const draftMode = ref<SegmentDraftMode>(null);
    const baselineDraft = ref<SegmentDraft | null>(null);
    const selectedSegment = computed(() => segments.value.find((segment) => segment.segment.segmentKey === selectedKey.value) ?? null);

    function syncDraftFromSelection()
    {
        if (draftMode.value === 'create')
        {
            return;
        }

        const segment = segments.value.find((candidate) => candidate.segment.segmentKey === selectedKey.value) ?? null;
        if (!segment)
        {
            selectedKey.value = null;
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
            return;
        }

        const nextDraft = createSegmentDraft(outputs.value, segment);
        draft.value = nextDraft;
        draftMode.value = 'edit';
        baselineDraft.value = cloneDraft(nextDraft);
    }

    const pageData = usePageData(async () => {
        const api = await useApiClient();
        return Promise.all([
            api.getRenderingSegmentsOverview(),
            api.getRenderingOutputs(),
        ]);
    }, {
        onSuccess: ([segmentsResponse, outputsResponse]) => {
            segments.value = segmentsResponse.segments ?? [];
            outputs.value = outputsResponse.outputs ?? [];
            syncDraftFromSelection();
        },
    });

    async function save()
    {
        if (!draft.value)
        {
            return;
        }

        const nextDraft = cloneDraft(draft.value);
        const nextSegment: SegmentDefinition = {
            segmentKey: nextDraft.segmentKey.trim(),
            title: nextDraft.title.trim(),
            runs: nextDraft.runs.map(normalizeRun).filter((run) => run.outputKey.trim()),
        };

        if (!nextSegment.segmentKey || !nextSegment.title || nextSegment.runs.length === 0)
        {
            throw new Error('Segment drafts require a key, title, and at least one output run.');
        }

        const overlapError = getSegmentRunOverlapError(nextSegment.runs);
        if (overlapError)
        {
            throw new Error(overlapError);
        }

        const api = await useApiClient();
        await api.addRenderingSegmentDefinition({ segment: nextSegment });

        if (nextDraft.showOnHome)
        {
            await api.upsertRenderingSegmentState({ segmentKey: nextSegment.segmentKey });
        }
        else
        {
            await api.removeRenderingSegmentState({ segmentKey: nextSegment.segmentKey });
        }

        await api.applyRenderingDraft();

        selectedKey.value = nextSegment.segmentKey;
        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
        await pageData.load();
        syncDraftFromSelection();
    }

    async function remove(key: string)
    {
        const api = await useApiClient();
        await api.removeRenderingSegmentDefinition({ segmentKey: key });

        if (selectedKey.value === key)
        {
            selectedKey.value = null;
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
        }

        await pageData.load();
    }

    function select(key: string)
    {
        selectedKey.value = key;
        syncDraftFromSelection();
    }

    function startCreate()
    {
        selectedKey.value = null;
        draftMode.value = 'create';
        draft.value = createSegmentDraft(outputs.value, null);
        baselineDraft.value = draft.value ? cloneDraft(draft.value) : null;
    }

    function discard()
    {
        if (draftMode.value === 'edit' && baselineDraft.value)
        {
            draft.value = cloneDraft(baselineDraft.value);
            return;
        }

        selectedKey.value = null;
        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
    }

    function patchDraft(patch: Partial<SegmentDraft>)
    {
        if (!draft.value)
        {
            return;
        }

        draft.value = {
            segmentKey: patch.segmentKey ?? draft.value.segmentKey,
            title: patch.title ?? draft.value.title,
            runs: patch.runs ? patch.runs.map(cloneRun) : draft.value.runs.map(cloneRun),
            showOnHome: patch.showOnHome ?? draft.value.showOnHome,
        };
    }

    return {
        segments,
        outputs,
        status: pageData.status,
        error: pageData.error,
        selectedKey,
        selectedSegment,
        draft,
        draftMode,
        load: pageData.load,
        save,
        remove,
        select,
        startCreate,
        discard,
        patchDraft,
    };
}