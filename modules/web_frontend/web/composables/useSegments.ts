import { computed, ref } from 'vue';

import type { SegmentDefinition, SegmentDefinitionRunsItem, SegmentsOverviewItem } from '@src/api/generated-client';
import { useApiClient } from '@src/composables/useApiClient';
import { usePageData } from '@src/composables/usePageData';

import type { OutputRecord } from './useOutputs';

export interface SegmentDraft
{
    segmentKey: string;
    title: string;
    curated: boolean;
    runs: Array<SegmentRun>;
}

export type SegmentDraftMode = 'create' | 'edit' | null;

export interface SegmentRun
{
    outputKey: string;
    pixelStart: number;
    pixelLength: number;
}

export interface SegmentOverviewItem
{
    segment: {
        segmentKey: string;
        title: string;
        curated: boolean;
        runs: Array<SegmentRun>;
    };
    active: boolean;
}

interface OutputTransportInfo
{
    title?: unknown;
    length?: unknown;
}

interface OutputTransport
{
    key?: unknown;
    info?: OutputTransportInfo | null;
    outputKey?: unknown;
    title?: unknown;
    length?: unknown;
}

function isRecord(value: unknown): value is Record<string, unknown>
{
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function normalizeOutput(output: unknown): OutputRecord
{
    const candidate = isRecord(output) ? output as OutputTransport : {};
    const info = isRecord(candidate.info) ? candidate.info : {};
    const outputKey = String(candidate.key ?? candidate.outputKey ?? '').trim();

    return {
        outputKey,
        title: String(info.title ?? candidate.title ?? outputKey).trim() || outputKey,
        type: '',
        length: Math.max(1, Number(info.length ?? candidate.length ?? 1)),
        enabled: true,
        config: {},
    };
}

function normalizeRunTransport(run: SegmentDefinitionRunsItem): SegmentRun
{
    return {
        outputKey: run.outputKey,
        pixelStart: Math.max(0, Number(run.physicalStart || 0)),
        pixelLength: Math.max(1, Number(run.physicalLength || 1)),
    };
}

function toSegmentTransportRun(run: SegmentRun): SegmentDefinitionRunsItem
{
    return {
        outputKey: run.outputKey,
        physicalStart: Math.max(0, Number(run.pixelStart || 0)),
        physicalLength: Math.max(1, Number(run.pixelLength || 1)),
    };
}

function normalizeSegmentOverview(item: SegmentsOverviewItem): SegmentOverviewItem
{
    return {
        segment: {
            segmentKey: item.segment.key,
            title: item.segment.title,
            curated: Boolean(item.segment.curated),
            runs: item.segment.runs.map(normalizeRunTransport),
        },
        active: Boolean(item.active),
    };
}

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

function createEmptyRun(outputs: ReadonlyArray<OutputRecord>): SegmentRun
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

export function createSegmentDraft(outputs: ReadonlyArray<OutputRecord>, source?: SegmentOverviewItem | null): SegmentDraft
{
    if (!source)
    {
        return {
            segmentKey: '',
            title: '',
            curated: false,
            runs: [createEmptyRun(outputs)],
        };
    }

    return {
        segmentKey: source.segment.segmentKey,
        title: source.segment.title,
        curated: Boolean(source.segment.curated),
        runs: source.segment.runs.map(cloneRun),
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

export function getSegmentRunBoundsError(runs: ReadonlyArray<SegmentRun>, outputs: ReadonlyArray<OutputRecord>)
{
    const outputLengths = new Map(outputs.map((output) => [output.outputKey, Math.max(0, Number(output.length || 0))]));

    for (const run of runs)
    {
        const outputKey = run.outputKey.trim();
        if (!outputKey)
        {
            continue;
        }

        const outputLength = outputLengths.get(outputKey);
        if (outputLength === undefined)
        {
            return `Run on ${outputKey} must target an existing output.`;
        }

        const pixelStart = Math.max(0, Number(run.pixelStart || 0));
        const pixelLength = Math.max(1, Number(run.pixelLength || 1));
        const pixelEnd = pixelStart + pixelLength;
        if (pixelEnd > outputLength)
        {
            return `Run on ${outputKey} exceeds output length (${outputLength} px).`;
        }
    }

    return null;
}

export function useSegments()
{
    const segments = ref<Array<SegmentOverviewItem>>([]);
    const outputs = ref<Array<OutputRecord>>([]);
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
            segments.value = Array.isArray(segmentsResponse)
                ? segmentsResponse.map((segment) => normalizeSegmentOverview(segment))
                : [];
            outputs.value = Array.isArray(outputsResponse)
                ? outputsResponse.map((output) => normalizeOutput(output))
                : [];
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
            key: nextDraft.segmentKey.trim(),
            title: nextDraft.title.trim(),
            curated: nextDraft.curated,
            runs: nextDraft.runs.map(normalizeRun).filter((run) => run.outputKey.trim()).map((run) => toSegmentTransportRun(run)),
        };

        if (!nextSegment.key || !nextSegment.title || nextSegment.runs.length === 0)
        {
            throw new Error('Segment drafts require a key, title, and at least one output run.');
        }

        const overlapError = getSegmentRunOverlapError(nextDraft.runs);
        if (overlapError)
        {
            throw new Error(overlapError);
        }

        const boundsError = getSegmentRunBoundsError(nextDraft.runs, outputs.value);
        if (boundsError)
        {
            throw new Error(boundsError);
        }

        const api = await useApiClient();
        await api.addRenderingSegmentDefinition(nextSegment);

        selectedKey.value = nextSegment.key;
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
            curated: patch.curated ?? draft.value.curated,
            runs: patch.runs ? patch.runs.map(cloneRun) : draft.value.runs.map(cloneRun),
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