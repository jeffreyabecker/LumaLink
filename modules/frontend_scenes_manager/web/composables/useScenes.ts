import { computed, ref } from 'vue';

import { useApiClient } from '@src/composables/useApiClient';
import { usePageData } from '@src/composables/usePageData';
import {
    inferSchemaControlKind,
    inferSchemaValueType,
    isJsonSchema,
    readSchemaDefault,
    readSchemaDescription,
    readSchemaIcon,
    readSchemaOptions,
    readSchemaProperties,
    readSchemaRequired,
    readSchemaTitle,
    type JsonSchema,
    type JsonSchemaOption,
} from '@src/types/jsonSchema';

export type SceneVisibilityFilter = 'all' | 'curated' | 'hidden';
export type SceneDraftMode = 'create' | 'edit' | null;
export type SceneBindingMode = 'literal' | 'expression' | 'reference';

export interface EffectCatalogEntry
{
    id: string;
    displayName: string;
    sourceModule: string;
    description: string;
    tags: string;
    parameters: JsonSchema;
}

export interface PaletteCatalogEntry
{
    kind: 'generator' | 'stopped';
    id: string;
    displayName: string;
    stops?: string | null;
    parameters: JsonSchema;
}

export interface SceneLookupChoice
{
    displayName: string;
    value: number | string;
}

export interface SceneAbstractParameterDescriptor
{
    id: string;
    displayName: string;
    type: 'Slider' | 'Toggle' | 'Select' | 'Lookup';
    minValue?: number | null;
    maxValue?: number | null;
    defaultValue?: number | null;
    choices: Array<SceneLookupChoice>;
    defaultChoice?: number | null;
    builtInType?: string | null;
    unit?: string | null;
    icon?: string | null;
}

export type ScalarValue = number | boolean | string;

export interface SceneExpressionValue
{
    expr: string;
}

export interface SceneReferenceValue
{
    ref: string;
}

export type SceneStageParameterValue = ScalarValue | SceneExpressionValue | SceneReferenceValue;

export interface SceneSchemaParameterField
{
    id: string;
    displayName: string;
    description: string;
    icon?: string;
    required: boolean;
    initialValue: ScalarValue;
    valueType: 'boolean' | 'integer' | 'number' | 'string' | 'unknown';
    controlType: 'select' | 'boolean' | 'number' | 'text';
    options: Array<JsonSchemaOption>;
}

export interface SceneBuiltInLookupDefinition
{
    builtInType: string;
    choices: Array<SceneLookupChoice>;
}

export interface SceneStageRecord
{
    stageIndex: number;
    effectId: string;
    parameters: Record<string, SceneStageParameterValue>;
}

export interface SceneDefinitionRecord
{
    kind: string;
    id: string;
    displayName: string;
    description: string;
    tags: Array<string>;
    abstractParameters: Array<SceneAbstractParameterDescriptor>;
    stages: Array<SceneStageRecord>;
}

export interface SceneDraft extends SceneDefinitionRecord
{
    curated: boolean;
}

export interface SceneValidationDiagnostic
{
    id: string;
    tone: 'danger' | 'warning';
    message: string;
    note: string;
}

function normalizeSceneStageParameterValue(value: unknown): SceneStageParameterValue
{
    if (value !== null && typeof value === 'object' && !Array.isArray(value))
    {
        if ('expr' in value && typeof value.expr === 'string')
        {
            return { expr: value.expr };
        }

        if ('ref' in value && typeof value.ref === 'string')
        {
            return { ref: value.ref };
        }
    }

    return value;
}

function isSceneStageParameterRecord(value: unknown): value is Record<string, unknown>
{
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function normalizeSceneStageParameters(value: unknown): Record<string, SceneStageParameterValue>
{
    if (Array.isArray(value))
    {
        return Object.fromEntries(value
            .filter((entry): entry is { parameterId: string; value: unknown } =>
                entry !== null && typeof entry === 'object' && 'parameterId' in entry && 'value' in entry &&
                typeof (entry as { parameterId?: unknown }).parameterId === 'string')
            .map((entry) => [entry.parameterId, normalizeSceneStageParameterValue(entry.value)]));
    }

    if (!isSceneStageParameterRecord(value))
    {
        return {};
    }

    return Object.fromEntries(
        Object.entries(value).map(([parameterId, parameterValue]) => [parameterId, normalizeSceneStageParameterValue(parameterValue)]),
    );
}

function normalizeEffectCatalogEntry(entry: unknown): EffectCatalogEntry | null
{
    if (!entry || typeof entry !== 'object')
    {
        return null;
    }

    const candidate = entry as Record<string, unknown>;
    return {
        id: typeof candidate.id === 'string' ? candidate.id : '',
        displayName: typeof candidate.displayName === 'string' ? candidate.displayName : '',
        sourceModule: typeof candidate.sourceModule === 'string' ? candidate.sourceModule : '',
        description: typeof candidate.description === 'string' ? candidate.description : '',
        tags: typeof candidate.tags === 'string' ? candidate.tags : '',
        parameters: isJsonSchema(candidate.parameters) ? candidate.parameters : {},
    };
}

function normalizePaletteCatalogEntry(entry: unknown): PaletteCatalogEntry | null
{
    if (!entry || typeof entry !== 'object')
    {
        return null;
    }

    const candidate = entry as Record<string, unknown>;
    return {
        kind: candidate.kind === 'stopped' ? 'stopped' : 'generator',
        id: typeof candidate.id === 'string' ? candidate.id : '',
        displayName: typeof candidate.displayName === 'string' ? candidate.displayName : '',
        stops: typeof candidate.stops === 'string' || candidate.stops === null ? candidate.stops : null,
        parameters: isJsonSchema(candidate.parameters) ? candidate.parameters : {},
    };
}

function normalizeSceneDocument(scene: Record<string, unknown>): SceneDefinitionRecord
{
    return {
        kind: typeof scene.kind === 'string' ? scene.kind : 'scene-definition',
        id: typeof scene.id === 'string' ? scene.id : '',
        displayName: typeof scene.displayName === 'string' ? scene.displayName : '',
        description: typeof scene.description === 'string' ? scene.description : '',
        tags: Array.isArray(scene.tags) ? scene.tags.filter((tag): tag is string => typeof tag === 'string') : [],
        abstractParameters: Array.isArray(scene.abstractParameters)
            ? scene.abstractParameters.map((parameter) => cloneAbstractParameter(parameter as SceneAbstractParameterDescriptor))
            : [],
        stages: Array.isArray(scene.stages)
            ? scene.stages.map((stage) => ({
                stageIndex: Number((stage as { stageIndex?: unknown }).stageIndex ?? 0),
                effectId: typeof (stage as { effectId?: unknown }).effectId === 'string' ? (stage as { effectId: string }).effectId : '',
                parameters: normalizeSceneStageParameters((stage as { parameters?: unknown }).parameters),
            }))
            : [],
    };
}

function toSceneDefinitionDocument(record: SceneDefinitionRecord)
{
    return {
        kind: record.kind,
        id: record.id,
        displayName: record.displayName,
        description: record.description,
        tags: [...record.tags],
        abstractParameters: record.abstractParameters.map(cloneAbstractParameter),
        stages: record.stages.map((stage) => ({
            stageIndex: stage.stageIndex,
            effectId: stage.effectId,
            parameters: Object.fromEntries(
                Object.entries(stage.parameters ?? {}).map(([parameterId, value]) => [parameterId, cloneStageParameterValue(value)]),
            ),
        })),
    };
}

export function listSchemaParameterFields(schema: JsonSchema): Array<SceneSchemaParameterField>
{
    const properties = readSchemaProperties(schema);
    const requiredIds = new Set(readSchemaRequired(schema));

    return Object.entries(properties).map(([id, propertySchema]) => {
        const options = readSchemaOptions(propertySchema);
        const valueType = inferSchemaValueType(propertySchema);
        const fallbackValue: ScalarValue = options[0]?.value ?? (valueType === 'boolean' ? false : valueType === 'string' ? '' : 0);
        const defaultValue = readSchemaDefault(propertySchema);
        const initialValue = typeof defaultValue === 'string' || typeof defaultValue === 'number' || typeof defaultValue === 'boolean'
            ? defaultValue
            : fallbackValue;

        return {
            id,
            displayName: readSchemaTitle(propertySchema, id),
            description: readSchemaDescription(propertySchema),
            icon: readSchemaIcon(propertySchema),
            required: requiredIds.has(id),
            initialValue,
            valueType,
            controlType: inferSchemaControlKind(propertySchema),
            options,
        };
    });
}

function cloneLookupChoice(choice: SceneLookupChoice): SceneLookupChoice
{
    return {
        displayName: choice.displayName,
        value: choice.value,
    };
}

function cloneScalarValue<TValue extends ScalarValue>(value: TValue): TValue
{
    if (Array.isArray(value))
    {
        return value.map((entry) => cloneScalarValue(entry as ScalarValue)) as unknown as TValue;
    }

    if (value !== null && typeof value === 'object')
    {
        return { ...(value as Record<string, unknown>) } as unknown as TValue;
    }

    return value;
}

export function isSceneExpressionValue(value: SceneStageParameterValue): value is SceneExpressionValue
{
    return value !== null && typeof value === 'object' && !Array.isArray(value) && 'expr' in value;
}

export function isSceneReferenceValue(value: SceneStageParameterValue): value is SceneReferenceValue
{
    return value !== null && typeof value === 'object' && !Array.isArray(value) && 'ref' in value;
}

function cloneStageParameterValue(value: SceneStageParameterValue): SceneStageParameterValue
{
    if (isSceneExpressionValue(value))
    {
        return { expr: value.expr };
    }

    if (isSceneReferenceValue(value))
    {
        return { ref: value.ref };
    }

    return cloneScalarValue(value);
}

function cloneAbstractParameter(parameter: SceneAbstractParameterDescriptor): SceneAbstractParameterDescriptor
{
    return {
        ...parameter,
        choices: parameter.choices?.map(cloneLookupChoice),
    };
}

function cloneStage(stage: SceneStageRecord): SceneStageRecord
{
    return {
        stageIndex: stage.stageIndex,
        effectId: stage.effectId,
        parameters: Object.fromEntries(
            Object.entries(stage.parameters ?? {}).map(([key, value]) => [key, cloneStageParameterValue(value)]),
        ),
    };
}

function cloneScene(scene: SceneDefinitionRecord): SceneDefinitionRecord
{
    return {
        kind: scene.kind,
        id: scene.id,
        displayName: scene.displayName,
        description: scene.description,
        tags: [...scene.tags],
        abstractParameters: scene.abstractParameters.map(cloneAbstractParameter),
        stages: scene.stages.map(cloneStage),
    };
}

function cloneDraft(scene: SceneDraft): SceneDraft
{
    return {
        ...cloneScene(scene),
        curated: scene.curated,
    };
}

function slugifyDisplayName(value: string)
{
    const slug = value
        .trim()
        .toLowerCase()
        .replace(/[^a-z0-9]+/g, '-')
        .replace(/^-+|-+$/g, '');

    return slug || 'scene';
}

function createUniqueSceneId(displayName: string, usedIds: ReadonlySet<string>)
{
    const base = slugifyDisplayName(displayName);
    if (!usedIds.has(base))
    {
        return base;
    }

    let suffix = 2;
    while (usedIds.has(`${base}-${suffix}`))
    {
        suffix += 1;
    }

    return `${base}-${suffix}`;
}

function ensureSceneIds(sceneIds: ReadonlyArray<string>)
{
    const orderedIds: Array<string> = [];
    const seen = new Set<string>();
    for (const sceneId of sceneIds)
    {
        if (!sceneId || seen.has(sceneId))
        {
            continue;
        }

        seen.add(sceneId);
        orderedIds.push(sceneId);
    }

    return orderedIds;
}

function moveArrayItem<TValue>(values: ReadonlyArray<TValue>, fromIndex: number, toIndex: number)
{
    if (fromIndex === toIndex || fromIndex < 0 || toIndex < 0 || fromIndex >= values.length || toIndex >= values.length)
    {
        return [...values];
    }

    const nextValues = [...values];
    const [movedValue] = nextValues.splice(fromIndex, 1);
    if (movedValue === undefined)
    {
        return nextValues;
    }

    nextValues.splice(toIndex, 0, movedValue);
    return nextValues;
}

function createDefaultStage(effectCatalog: ReadonlyArray<EffectCatalogEntry>, effectId?: string): SceneStageRecord
{
    const effect = effectCatalog.find((entry) => entry.id === effectId) ?? effectCatalog[0] ?? null;
    return {
        stageIndex: 0,
        effectId: effect?.id ?? '',
        parameters: Object.fromEntries(
            listSchemaParameterFields(effect?.parameters ?? {}).map((parameter) => [parameter.id, cloneScalarValue(parameter.initialValue)]),
        ),
    };
}

export function createDefaultSceneDraft(effectCatalog: ReadonlyArray<EffectCatalogEntry>): SceneDraft
{
    return {
        kind: 'scene-definition',
        id: '',
        displayName: '',
        description: '',
        tags: [],
        abstractParameters: [],
        stages: [createDefaultStage(effectCatalog)],
        curated: false,
    };
}

function createDraftFromScene(scene: SceneDefinitionRecord, curated: boolean): SceneDraft
{
    return {
        ...cloneScene(scene),
        curated,
    };
}

export function parseSceneTags(value: string)
{
    return value
        .split(',')
        .map((tag) => tag.trim())
        .filter(Boolean)
        .filter((tag, index, entries) => entries.indexOf(tag) === index);
}

export function serializeSceneTags(tags: ReadonlyArray<string>)
{
    return tags.join(', ');
}

export function getSceneBindingMode(value: SceneStageParameterValue | undefined): SceneBindingMode
{
    if (value === undefined)
    {
        return 'literal';
    }

    if (isSceneExpressionValue(value))
    {
        return 'expression';
    }

    if (isSceneReferenceValue(value))
    {
        return 'reference';
    }

    return 'literal';
}

function findLookupDefinition(builtInLookups: ReadonlyArray<SceneBuiltInLookupDefinition>, builtInType: string | undefined)
{
    if (!builtInType)
    {
        return null;
    }

    return builtInLookups.find((lookup) => lookup.builtInType === builtInType) ?? null;
}

function normalizeSceneAbstractParameter(parameter: SceneAbstractParameterDescriptor): SceneAbstractParameterDescriptor
{
    const normalizedChoices = (parameter.choices ?? [])
        .map((choice) => ({
            displayName: choice.displayName.trim(),
            value: choice.value,
        }))
        .filter((choice) => choice.displayName.length > 0);

    return {
        id: parameter.id.trim(),
        displayName: parameter.displayName.trim(),
        type: parameter.type,
        minValue: parameter.minValue,
        maxValue: parameter.maxValue,
        defaultValue: parameter.defaultValue,
        choices: normalizedChoices,
        defaultChoice: parameter.defaultChoice,
        builtInType: parameter.builtInType?.trim() || undefined,
        unit: parameter.unit?.trim() || undefined,
        icon: parameter.icon?.trim() || undefined,
    };
}

function normalizeSceneStage(stage: SceneStageRecord, stageIndex: number): SceneStageRecord
{
    return {
        stageIndex,
        effectId: stage.effectId.trim(),
        parameters: Object.fromEntries(
            Object.entries(stage.parameters ?? {}).map(([key, value]) => [key, cloneStageParameterValue(value)]),
        ),
    };
}

function compareSceneNames(left: SceneDefinitionRecord, right: SceneDefinitionRecord)
{
    return left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id);
}

export function getSceneValidationDiagnostics(
    draft: SceneDraft | null,
    effectCatalog: ReadonlyArray<EffectCatalogEntry>,
    builtInLookups: ReadonlyArray<SceneBuiltInLookupDefinition>,
): Array<SceneValidationDiagnostic>
{
    if (!draft)
    {
        return [];
    }

    const diagnostics: Array<SceneValidationDiagnostic> = [];
    const seenParameterIds = new Set<string>();

    if (!draft.displayName.trim())
    {
        diagnostics.push({
            id: 'display-name',
            tone: 'danger',
            message: 'Display name is required.',
            note: 'Give the scene a user-facing title before saving.',
        });
    }

    for (let index = 0; index < draft.abstractParameters.length; index += 1)
    {
        const parameter = draft.abstractParameters[index]!;
        const parameterId = parameter.id.trim();
        const prefix = `parameter-${index}`;

        if (!parameterId)
        {
            diagnostics.push({
                id: `${prefix}-id`,
                tone: 'danger',
                message: `Abstract parameter ${index + 1} requires a key.`,
                note: 'Use a stable identifier such as speed or profile.',
            });
        }
        else if (seenParameterIds.has(parameterId))
        {
            diagnostics.push({
                id: `${prefix}-duplicate`,
                tone: 'danger',
                message: `Abstract parameter key ${parameterId} is duplicated.`,
                note: 'Each abstract parameter id must be unique so stage bindings can resolve reliably.',
            });
        }
        else
        {
            seenParameterIds.add(parameterId);
        }

        if (!parameter.displayName.trim())
        {
            diagnostics.push({
                id: `${prefix}-label`,
                tone: 'warning',
                message: `Abstract parameter ${parameterId || index + 1} has no label.`,
                note: 'Add a display label so the control reads clearly in the editor and future launch UX.',
            });
        }

        if (parameter.type === 'Slider')
        {
            if (parameter.minValue === undefined || parameter.maxValue === undefined || parameter.defaultValue === undefined)
            {
                diagnostics.push({
                    id: `${prefix}-slider-bounds`,
                    tone: 'danger',
                    message: `Slider parameter ${parameterId || index + 1} needs min, max, and default values.`,
                    note: 'Define the full numeric range before saving.',
                });
            }
            else if (parameter.minValue > parameter.maxValue)
            {
                diagnostics.push({
                    id: `${prefix}-slider-order`,
                    tone: 'danger',
                    message: `Slider parameter ${parameterId || index + 1} has min greater than max.`,
                    note: 'Swap the range values so the slider can clamp correctly.',
                });
            }
        }

        if (parameter.type === 'Select')
        {
            const choices = parameter.choices ?? [];
            if (choices.length === 0)
            {
                diagnostics.push({
                    id: `${prefix}-select-choices`,
                    tone: 'danger',
                    message: `Select parameter ${parameterId || index + 1} needs at least one choice.`,
                    note: 'Add the available options and set a default choice index.',
                });
            }

            if (choices.length > 0 && (parameter.defaultChoice === undefined || parameter.defaultChoice < 0 || parameter.defaultChoice >= choices.length))
            {
                diagnostics.push({
                    id: `${prefix}-select-default`,
                    tone: 'danger',
                    message: `Select parameter ${parameterId || index + 1} has an invalid default choice.`,
                    note: 'Pick one of the declared choices as the default.',
                });
            }
        }

        if (parameter.type === 'Lookup')
        {
            const builtInLookup = findLookupDefinition(builtInLookups, parameter.builtInType);
            const choices = builtInLookup?.choices ?? parameter.choices ?? [];

            if (!parameter.builtInType && choices.length === 0)
            {
                diagnostics.push({
                    id: `${prefix}-lookup-source`,
                    tone: 'danger',
                    message: `Lookup parameter ${parameterId || index + 1} needs either a built-in lookup or custom choices.`,
                    note: 'Choose a built-in lookup source or define custom choices in the editor.',
                });
            }

            if (parameter.builtInType && !builtInLookup && builtInLookups.length > 0)
            {
                diagnostics.push({
                    id: `${prefix}-lookup-missing`,
                    tone: 'danger',
                    message: `Lookup parameter ${parameterId || index + 1} references an unknown built-in lookup.`,
                    note: 'Pick one of the lookups returned by the Scene management API.',
                });
            }

            if (choices.length > 0 && (parameter.defaultChoice === undefined || parameter.defaultChoice < 0 || parameter.defaultChoice >= choices.length))
            {
                diagnostics.push({
                    id: `${prefix}-lookup-default`,
                    tone: 'danger',
                    message: `Lookup parameter ${parameterId || index + 1} has an invalid default choice.`,
                    note: 'Select a valid default choice index for the active lookup choices.',
                });
            }
        }
    }

    if (draft.stages.length === 0)
    {
        diagnostics.push({
            id: 'stages-empty',
            tone: 'danger',
            message: 'At least one stage is required.',
            note: 'Add a source stage before saving the scene.',
        });
    }

    for (let stageIndex = 0; stageIndex < draft.stages.length; stageIndex += 1)
    {
        const stage = draft.stages[stageIndex]!;
        const effect = effectCatalog.find((entry) => entry.id === stage.effectId) ?? null;
        const prefix = `stage-${stageIndex}`;

        if (!stage.effectId.trim())
        {
            diagnostics.push({
                id: `${prefix}-effect-empty`,
                tone: 'danger',
                message: `Stage ${stageIndex + 1} requires an effect.`,
                note: 'Pick one effect from the catalog to define this stage.',
            });
            continue;
        }

        if (!effect)
        {
            diagnostics.push({
                id: `${prefix}-effect-missing`,
                tone: 'danger',
                message: `Stage ${stageIndex + 1} references unknown effect ${stage.effectId}.`,
                note: 'Re-select the effect so the parameter contract matches the current catalog.',
            });
            continue;
        }

        const parameterFields = listSchemaParameterFields(effect.parameters);
        for (const descriptor of parameterFields)
        {
            const binding = stage.parameters?.[descriptor.id];
            if (binding === undefined)
            {
                diagnostics.push({
                    id: `${prefix}-missing-${descriptor.id}`,
                    tone: 'danger',
                    message: `Stage ${stageIndex + 1} is missing a binding for ${descriptor.displayName}.`,
                    note: 'Add a literal value, expression, or lookup reference for every effect parameter.',
                });
                continue;
            }

            if (isSceneReferenceValue(binding))
            {
                const target = draft.abstractParameters.find((parameter) => parameter.id.trim() === binding.ref.trim()) ?? null;
                if (!target)
                {
                    diagnostics.push({
                        id: `${prefix}-reference-${descriptor.id}`,
                        tone: 'danger',
                        message: `Stage ${stageIndex + 1} references missing abstract parameter ${binding.ref}.`,
                        note: 'Create that abstract parameter or switch the binding source.',
                    });
                }
                else if (target.type !== 'Lookup')
                {
                    diagnostics.push({
                        id: `${prefix}-reference-type-${descriptor.id}`,
                        tone: 'warning',
                        message: `Stage ${stageIndex + 1} uses ref for ${descriptor.displayName} but ${binding.ref} is not a Lookup parameter.`,
                        note: 'Use expr for numeric abstract parameters and ref only for Lookup parameters.',
                    });
                }
            }

            if (isSceneExpressionValue(binding) && !binding.expr.trim())
            {
                diagnostics.push({
                    id: `${prefix}-expr-${descriptor.id}`,
                    tone: 'danger',
                    message: `Stage ${stageIndex + 1} has an empty expression for ${descriptor.displayName}.`,
                    note: 'Enter an arithmetic expression or switch the source back to a literal value.',
                });
            }
        }

        const knownParameterIds = new Set(parameterFields.map((parameter) => parameter.id));
        for (const parameterId of Object.keys(stage.parameters ?? {}))
        {
            if (!knownParameterIds.has(parameterId))
            {
                diagnostics.push({
                    id: `${prefix}-extra-${parameterId}`,
                    tone: 'warning',
                    message: `Stage ${stageIndex + 1} includes stale binding ${parameterId}.`,
                    note: 'Remove stale parameter bindings after changing the stage effect.',
                });
            }
        }
    }

    return diagnostics;
}

export function useScenes()
{
    const scenes = ref<Array<SceneDefinitionRecord>>([]);
    const effectCatalog = ref<Array<EffectCatalogEntry>>([]);
    const paletteCatalog = ref<Array<PaletteCatalogEntry>>([]);
    const builtInLookups = ref<Array<SceneBuiltInLookupDefinition>>([]);
    const homepageSceneIds = ref<Array<string>>([]);
    const selectedKey = ref<string | null>(null);
    const selectedVisibilityFilter = ref<SceneVisibilityFilter>('all');
    const draft = ref<SceneDraft | null>(null);
    const draftMode = ref<SceneDraftMode>(null);
    const baselineDraft = ref<SceneDraft | null>(null);

    const selectedScene = computed(() => scenes.value.find((scene) => scene.id === selectedKey.value) ?? null);

    function isCurated(id: string)
    {
        return homepageSceneIds.value.includes(id);
    }

    function homepagePosition(id: string)
    {
        return homepageSceneIds.value.indexOf(id);
    }

    function matchesVisibilityFilter(id: string)
    {
        if (selectedVisibilityFilter.value === 'all')
        {
            return true;
        }

        const curated = isCurated(id);
        return selectedVisibilityFilter.value === 'curated' ? curated : !curated;
    }

    function syncSelectionVisibility()
    {
        if (!selectedKey.value)
        {
            return;
        }

        if (!matchesVisibilityFilter(selectedKey.value))
        {
            selectedKey.value = null;
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
        }
    }

    function syncDraftFromSelection()
    {
        if (draftMode.value === 'create')
        {
            return;
        }

        const scene = scenes.value.find((entry) => entry.id === selectedKey.value) ?? null;
        if (!scene)
        {
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
            return;
        }

        const nextDraft = createDraftFromScene(scene, isCurated(scene.id));
        draft.value = nextDraft;
        draftMode.value = 'edit';
        baselineDraft.value = cloneDraft(nextDraft);
    }

    const pageData = usePageData(async () => {
        const api = await useApiClient();
        return Promise.all([
            api.getEffectCatalog(),
            api.getPaletteCatalog(),
            api.listScenes(),
            api.getHomepageSceneIds(),
        ] as const);
    }, {
        onSuccess: ([
            effectCatalogResponse,
            paletteCatalogResponse,
            scenesResponse,
            homepageResponse,
        ]: [unknown, unknown, unknown, unknown]) => {
            effectCatalog.value = Array.isArray(effectCatalogResponse)
                ? effectCatalogResponse
                    .map((entry) => normalizeEffectCatalogEntry(entry))
                    .filter((entry): entry is EffectCatalogEntry => entry !== null && entry.id.length > 0)
                : [];
            paletteCatalog.value = Array.isArray(paletteCatalogResponse)
                ? paletteCatalogResponse
                    .map((entry) => normalizePaletteCatalogEntry(entry))
                    .filter((entry): entry is PaletteCatalogEntry => entry !== null && entry.id.length > 0)
                : [];
            scenes.value = (Array.isArray(scenesResponse) ? scenesResponse : [])
                .map((scene) => normalizeSceneDocument(scene as Record<string, unknown>))
                .sort(compareSceneNames);
            homepageSceneIds.value = ensureSceneIds(
                Array.isArray(homepageResponse) ? homepageResponse.filter((entry): entry is string => typeof entry === 'string') : [],
            );
            builtInLookups.value = [];

            if (selectedKey.value && !scenes.value.some((scene) => scene.id === selectedKey.value))
            {
                selectedKey.value = null;
            }

            syncSelectionVisibility();
            syncDraftFromSelection();
        },
    });

    function select(key: string)
    {
        selectedKey.value = key;
        syncDraftFromSelection();
    }

    function setVisibilityFilter(filter: SceneVisibilityFilter)
    {
        selectedVisibilityFilter.value = filter;
        syncSelectionVisibility();
    }

    function startCreate(initial?: Partial<SceneDraft>)
    {
        selectedKey.value = null;
        draftMode.value = 'create';

        const nextDraft = createDefaultSceneDraft(effectCatalog.value);
        draft.value = {
            ...nextDraft,
            ...initial,
            tags: initial?.tags ? [...initial.tags] : nextDraft.tags,
            abstractParameters: initial?.abstractParameters
                ? initial.abstractParameters.map(cloneAbstractParameter)
                : nextDraft.abstractParameters,
            stages: initial?.stages
                ? initial.stages.map(cloneStage)
                : nextDraft.stages,
            curated: initial?.curated ?? nextDraft.curated,
        };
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

    function patchDraft(patch: Partial<SceneDraft>)
    {
        if (!draft.value)
        {
            return;
        }

        draft.value = {
            ...draft.value,
            ...patch,
            tags: patch.tags ? [...patch.tags] : [...draft.value.tags],
            abstractParameters: patch.abstractParameters
                ? patch.abstractParameters.map(cloneAbstractParameter)
                : draft.value.abstractParameters.map(cloneAbstractParameter),
            stages: patch.stages
                ? patch.stages.map(cloneStage)
                : draft.value.stages.map(cloneStage),
            curated: patch.curated ?? draft.value.curated,
        };
    }

    async function save()
    {
        if (!draft.value)
        {
            return;
        }

        const diagnostics = getSceneValidationDiagnostics(draft.value, effectCatalog.value, builtInLookups.value)
            .filter((diagnostic) => diagnostic.tone === 'danger');
        if (diagnostics.length > 0)
        {
            throw new Error(diagnostics[0]!.message);
        }

        const api = await useApiClient();
        const usedIds = new Set(scenes.value.map((scene) => scene.id).filter((sceneId) => sceneId !== draft.value?.id));
        const nextId = draftMode.value === 'create'
            ? createUniqueSceneId(draft.value.displayName, usedIds)
            : draft.value.id.trim();

        const nextRecord: SceneDefinitionRecord = {
            kind: 'scene-definition',
            id: nextId,
            displayName: draft.value.displayName.trim(),
            description: draft.value.description.trim(),
            tags: [...draft.value.tags],
            abstractParameters: draft.value.abstractParameters.map(normalizeSceneAbstractParameter),
            stages: draft.value.stages.map((stage, index) => normalizeSceneStage(stage, index)),
        };

        await api.upsertSceneDefinition({
            sceneId: nextRecord.id,
            body: toSceneDefinitionDocument(nextRecord),
        });

        const nextHomepageIds = draft.value.curated
            ? ensureSceneIds([...homepageSceneIds.value, nextRecord.id])
            : homepageSceneIds.value.filter((sceneId) => sceneId !== nextRecord.id);
        await api.setHomepageSceneIds({ sceneIds: nextHomepageIds });

        selectedKey.value = nextRecord.id;
        draft.value = null;
        draftMode.value = null;
        baselineDraft.value = null;
        await pageData.load();
        syncDraftFromSelection();
    }

    async function remove(key: string)
    {
        const api = await useApiClient();
        await api.removeSceneDefinition({ sceneId: key });

        const nextHomepageIds = homepageSceneIds.value.filter((sceneId) => sceneId !== key);
        await api.setHomepageSceneIds({ sceneIds: nextHomepageIds });

        if (selectedKey.value === key)
        {
            selectedKey.value = null;
            draft.value = null;
            draftMode.value = null;
            baselineDraft.value = null;
        }

        await pageData.load();
    }

    async function toggleCuration(key: string, curated: boolean)
    {
        const api = await useApiClient();
        const nextHomepageIds = curated
            ? ensureSceneIds([...homepageSceneIds.value, key])
            : homepageSceneIds.value.filter((sceneId) => sceneId !== key);

        await api.setHomepageSceneIds({ sceneIds: nextHomepageIds });
        homepageSceneIds.value = nextHomepageIds;

        if (draft.value && draft.value.id === key)
        {
            draft.value = {
                ...draft.value,
                curated,
            };
        }

        syncSelectionVisibility();
    }

    async function reorderHomepageScene(key: string, toIndex: number)
    {
        const fromIndex = homepageSceneIds.value.indexOf(key);
        if (fromIndex < 0)
        {
            return;
        }

        const nextHomepageIds = ensureSceneIds(moveArrayItem(homepageSceneIds.value, fromIndex, toIndex));
        const api = await useApiClient();
        await api.setHomepageSceneIds({ sceneIds: nextHomepageIds });
        homepageSceneIds.value = nextHomepageIds;
    }

    async function moveHomepageScene(key: string, direction: -1 | 1)
    {
        const fromIndex = homepageSceneIds.value.indexOf(key);
        if (fromIndex < 0)
        {
            return;
        }

        const toIndex = fromIndex + direction;
        if (toIndex < 0 || toIndex >= homepageSceneIds.value.length)
        {
            return;
        }

        await reorderHomepageScene(key, toIndex);
    }

    function duplicate(source?: SceneDraft | SceneDefinitionRecord | null)
    {
        const origin = source
            ? ('curated' in source ? cloneDraft(source as SceneDraft) : createDraftFromScene(source as SceneDefinitionRecord, false))
            : (draft.value ? cloneDraft(draft.value) : (selectedScene.value ? createDraftFromScene(selectedScene.value, false) : null));
        if (!origin)
        {
            return;
        }

        startCreate({
            ...origin,
            id: '',
            displayName: origin.displayName ? `${origin.displayName} Copy` : '',
            curated: false,
        });
    }

    return {
        scenes,
        effectCatalog,
        paletteCatalog,
        builtInLookups,
        homepageSceneIds,
        status: pageData.status,
        error: pageData.error,
        selectedKey,
        selectedVisibilityFilter,
        draft,
        draftMode,
        selectedScene,
        load: pageData.load,
        save,
        remove,
        select,
        startCreate,
        discard,
        patchDraft,
        duplicate,
        toggleCuration,
        setVisibilityFilter,
        reorderHomepageScene,
        moveHomepageScene,
        homepagePosition,
        isCurated,
        matchesVisibilityFilter,
    };
}