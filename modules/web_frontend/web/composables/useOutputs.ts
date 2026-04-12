import { computed, ref } from 'vue';

import type {
    OutputDefinition,
    GetHardwareSnapshotResponse,
} from '@src/api/generated-client';
import { useApiClient } from '@src/composables/useApiClient';
import { usePageData } from '@src/composables/usePageData';

export interface OutputCapability
{
    type: string;
    description?: string;
    configSchema?: Record<string, unknown>;
    resourceHints?: Array<string>;
}

export interface OutputRecord
{
    outputKey: string;
    title: string;
    type: string;
    length: number;
    enabled: boolean;
    config: Record<string, unknown>;
}

export type HardwareSnapshot = GetHardwareSnapshotResponse;
export type OutputDraft = OutputRecord;
export type OutputDraftMode = 'create' | 'edit' | null;

interface OutputTransportInfo
{
    title?: unknown;
    enabled?: unknown;
    length?: unknown;
    type?: unknown;
}

interface OutputTransport
{
    key?: unknown;
    info?: OutputTransportInfo | null;
    variant?: unknown;
    outputKey?: unknown;
    title?: unknown;
    type?: unknown;
    length?: unknown;
    enabled?: unknown;
    config?: unknown;
}

export interface OutputAvailability
{
    label: 'Ready' | 'Limited' | 'Supported' | 'Unknown';
    tone: 'success' | 'warning' | 'loading';
    summary: string;
}

function isRecord(value: unknown): value is Record<string, unknown>
{
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function toRecord(value: unknown)
{
    return isRecord(value) ? value : {};
}

function normalizeOutputDefinition(output: OutputDefinition): OutputRecord
{
    const candidate = output as OutputTransport;
    const info = isRecord(candidate.info) ? candidate.info : {};
    const variant = toRecord(candidate.variant);
    const config = isRecord(candidate.config) ? candidate.config : variant;

    const outputKey = String(candidate.key ?? candidate.outputKey ?? '').trim();
    const title = String(info.title ?? candidate.title ?? outputKey).trim();
    const type = String(info.type ?? candidate.type ?? '').trim();
    const length = Math.max(1, Number(info.length ?? candidate.length ?? 1));
    const enabled = Boolean(info.enabled ?? candidate.enabled ?? true);

    return {
        outputKey,
        title: title || outputKey,
        type,
        length,
        enabled,
        config: { ...config },
    };
}

function normalizeCapabilities(response: unknown): Array<OutputCapability>
{
    if (Array.isArray(response))
    {
        return response.filter(isRecord).map((entry) => ({
            type: String(entry.type ?? ''),
            description: typeof entry.description === 'string' ? entry.description : '',
            configSchema: isRecord(entry.configSchema) ? entry.configSchema : undefined,
            resourceHints: Array.isArray(entry.resourceHints)
                ? entry.resourceHints.filter((hint): hint is string => typeof hint === 'string')
                : [],
        })).filter((entry) => entry.type.length > 0);
    }

    if (isRecord(response) && Array.isArray(response.capabilities))
    {
        return normalizeCapabilities(response.capabilities);
    }

    return [];
}

function toOutputTransport(output: OutputRecord): OutputDefinition
{
    return {
        key: output.outputKey,
        info: {
            title: output.title,
            enabled: output.enabled,
            length: output.length,
            type: output.type,
        },
        variant: { ...output.config },
    } as OutputDefinition;
}

function cloneOutput(output: OutputRecord): OutputRecord
{
    return {
        ...output,
        config: isRecord(output.config) ? { ...output.config } : {},
    };
}

function readSchemaProperties(schema: Record<string, unknown> | undefined)
{
    if (!schema || !isRecord(schema.properties))
    {
        return {};
    }

    const configProperty = schema.properties.config;
    if (isRecord(configProperty) && isRecord(configProperty.properties))
    {
        return configProperty.properties;
    }

    return Object.fromEntries(Object.entries(schema.properties).filter(([key, property]) => {
        if (key === 'id' || key === 'tp' || key === 'len' || key === 'title' || key === 'type' || key === 'length')
        {
            return false;
        }

        return !isRecord(property) || property.const === undefined;
    }));
}

function resolveSchemaDefault(schema: unknown): unknown
{
    if (!isRecord(schema))
    {
        return '';
    }

    if (schema.default !== undefined)
    {
        return schema.default;
    }

    if (schema.const !== undefined)
    {
        return schema.const;
    }

    if (Array.isArray(schema.enum) && schema.enum.length > 0)
    {
        return schema.enum[0];
    }

    if (schema.type === 'boolean')
    {
        return false;
    }

    if (schema.type === 'integer' || schema.type === 'number')
    {
        return typeof schema.minimum === 'number' ? schema.minimum : 0;
    }

    return '';
}

function resolveDefaultLength(capability: OutputCapability | null)
{
    const properties = readSchemaProperties(capability?.configSchema as Record<string, unknown> | undefined);
    const lengthSchema = isRecord((capability?.configSchema as Record<string, unknown> | undefined)?.properties)
        ? ((capability?.configSchema as Record<string, unknown>).properties as Record<string, unknown>).len
        : undefined;

    if (isRecord(lengthSchema))
    {
        const rawDefault = resolveSchemaDefault(lengthSchema);
        const nextLength = Number(rawDefault);
        if (Number.isFinite(nextLength) && nextLength > 0)
        {
            return nextLength;
        }

        if (typeof lengthSchema.minimum === 'number' && lengthSchema.minimum > 0)
        {
            return lengthSchema.minimum;
        }
    }

    if (Object.keys(properties).length === 0)
    {
        return 1;
    }

    return 1;
}

export function getOutputCapability(capabilities: ReadonlyArray<OutputCapability>, type: string)
{
    return capabilities.find((capability) => capability.type === type) ?? null;
}

export function buildOutputConfigDefaults(capability: OutputCapability | null)
{
    const properties = readSchemaProperties(capability?.configSchema as Record<string, unknown> | undefined);
    return Object.fromEntries(Object.entries(properties).map(([key, schema]) => [key, resolveSchemaDefault(schema)]));
}

function describeResourcePool(pool: HardwareSnapshot['resourcePools'][number] | undefined)
{
    if (!pool)
    {
        return '';
    }

    return `${pool.availableCount}/${pool.totalCount} ${pool.resourceType} available`;
}

export function getOutputAvailability(capability: OutputCapability | null, hardware: HardwareSnapshot | null): OutputAvailability
{
    if (!capability)
    {
        return {
            label: 'Unknown',
            tone: 'warning',
            summary: 'Capability metadata is unavailable for this output type.',
        };
    }

    const resourceHints = Array.isArray(capability.resourceHints) ? capability.resourceHints : [];
    if (resourceHints.length === 0)
    {
        return {
            label: 'Ready',
            tone: 'success',
            summary: capability.description || 'No constrained hardware resources are required.',
        };
    }

    if (!hardware)
    {
        return {
            label: 'Supported',
            tone: 'loading',
            summary: `Requires ${resourceHints.join(', ')}. Hardware availability is still loading.`,
        };
    }

    const pools = new Map(hardware.resourcePools.map((pool) => [pool.resourceType, pool]));
    const missingPool = resourceHints.find((hint) => !pools.has(hint));
    if (missingPool)
    {
        return {
            label: 'Supported',
            tone: 'warning',
            summary: `Requires ${resourceHints.join(', ')}. ${missingPool} was not reported by the hardware snapshot.`,
        };
    }

    const limitedPool = resourceHints.find((hint) => (pools.get(hint)?.availableCount ?? 0) <= 0);
    if (limitedPool)
    {
        return {
            label: 'Limited',
            tone: 'warning',
            summary: describeResourcePool(pools.get(limitedPool)) || `${limitedPool} is fully allocated.`,
        };
    }

    return {
        label: 'Ready',
        tone: 'success',
        summary: resourceHints.map((hint) => describeResourcePool(pools.get(hint))).filter(Boolean).join(' · '),
    };
}

export function createOutputDraft(
    capabilities: ReadonlyArray<OutputCapability>,
    partial: Partial<OutputDefinition | OutputDraft> = {},
): OutputDraft
{
    const partialOutput = normalizeOutputDefinition(partial as OutputDefinition);
    const draftType = partialOutput.type.trim();
    const outputKey = partialOutput.outputKey.trim();
    const draftTitle = partialOutput.title.trim();
    const capability = getOutputCapability(capabilities, draftType) ?? capabilities[0] ?? null;

    return {
        outputKey,
        title: draftTitle || outputKey,
        type: draftType || capability?.type || '',
        length: Math.max(1, Number(partialOutput.length ?? resolveDefaultLength(capability))),
        enabled: partialOutput.enabled,
        config: Object.keys(partialOutput.config).length > 0
            ? { ...partialOutput.config }
            : buildOutputConfigDefaults(capability),
    };
}

export function useOutputs()
{
    const outputs = ref<Array<OutputRecord>>([]);
    const capabilities = ref<Array<OutputCapability>>([]);
    const hardware = ref<HardwareSnapshot | null>(null);
    const selectedKey = ref<string | null>(null);
    const draft = ref<OutputDraft | null>(null);
    const draftMode = ref<OutputDraftMode>(null);
    const baselineDraft = ref<OutputDraft | null>(null);
    const selectedOutput = computed(() => outputs.value.find((output) => output.outputKey === selectedKey.value) ?? null);

    function syncDraftFromSelection()
    {
        if (draftMode.value === 'create')
        {
            return;
        }

        const output = outputs.value.find((candidate) => candidate.outputKey === selectedKey.value) ?? null;
        if (!output)
        {
            selectedKey.value = null;
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
            return;
        }

        const nextDraft = cloneOutput(output);
        draft.value = nextDraft;
        draftMode.value = 'edit';
        baselineDraft.value = cloneOutput(nextDraft);
    }

    const pageData = usePageData(async () => {
        const api = await useApiClient();
        return Promise.all([
            api.getRenderingOutputs(),
            api.getRenderingOutputCapabilities(),
            api.getHardwareSnapshot(),
        ]);
    }, {
        onSuccess: ([outputsResponse, capabilitiesResponse, hardwareResponse]) => {
            outputs.value = Array.isArray(outputsResponse)
                ? outputsResponse.map((output) => normalizeOutputDefinition(output))
                : [];
            capabilities.value = normalizeCapabilities(capabilitiesResponse);
            hardware.value = hardwareResponse;
            syncDraftFromSelection();
        },
    });

    async function save()
    {
        if (!draft.value)
        {
            return;
        }

        const nextOutput = createOutputDraft(capabilities.value, draft.value);
        if (!nextOutput.outputKey.trim() || !nextOutput.title.trim() || !nextOutput.type.trim() || nextOutput.length <= 0)
        {
            throw new Error('Output drafts require a key, title, type, and positive length.');
        }

        const api = await useApiClient();
        await api.addRenderingOutput(toOutputTransport(nextOutput));
        selectedKey.value = nextOutput.outputKey;
        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
        await pageData.load();
        syncDraftFromSelection();
    }

    async function remove(key: string)
    {
        const api = await useApiClient();
        await api.removeRenderingOutput({ outputKey: key });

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
        draft.value = createOutputDraft(capabilities.value);
        baselineDraft.value = draft.value ? cloneOutput(draft.value) : null;
    }

    function discard()
    {
        if (draftMode.value === 'edit' && baselineDraft.value)
        {
            draft.value = cloneOutput(baselineDraft.value);
            return;
        }

        selectedKey.value = null;
        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
    }

    function patchDraft(patch: Partial<OutputDraft>)
    {
        if (!draft.value)
        {
            return;
        }

        draft.value = {
            outputKey: patch.outputKey ?? draft.value.outputKey,
            title: patch.title ?? draft.value.title,
            type: patch.type ?? draft.value.type,
            length: patch.length ?? draft.value.length,
            enabled: patch.enabled ?? draft.value.enabled,
            config: patch.config && isRecord(patch.config)
                ? { ...patch.config }
                : { ...draft.value.config },
        };
    }

    return {
        outputs,
        capabilities,
        hardware,
        status: pageData.status,
        error: pageData.error,
        selectedKey,
        selectedOutput,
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