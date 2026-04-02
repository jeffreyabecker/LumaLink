import '@shell/styles.css';
import '@modules/web_frontend/scenes/page.css';

import { createApi } from '@shell/api/http-api.js';
import { resolveLookupChoices } from '@modules/web_frontend/composite-parser/builtins.js';
import { createEffectCatalogIndex } from '@modules/web_frontend/composite-parser/validation.js';
import { serializeResolvedStagesForPayload } from '@modules/web_frontend/composite-parser/resolver.js';
import {
  readCachedSceneManagementSnapshot,
  writeCachedSceneManagementSnapshot,
} from '@modules/web_frontend/scenes/cache.js';
import {
  buildSceneDraftDiagnostics,
  buildSceneManagementViewModel,
  createAbstractParameterDraft,
  createDuplicateSceneDraft,
  createSceneDraft,
  createSceneDraftFromEntry,
  createStageDraft,
  summarizeAbstractParameter,
} from '@modules/web_frontend/scenes/model.js';
import {
  deleteScene,
  loadSceneManagementSnapshot,
  saveScene,
  saveSceneCuration,
} from '@modules/web_frontend/scenes/service.js';

const DefaultMillisecondsPerTick = 33;
const ParameterTypes = ['Slider', 'Toggle', 'Select', 'Lookup'];

function getPageRoot(documentRef = document)
{
  return documentRef.querySelector('[data-shell-slot="page"]');
}

function qs(root, selector)
{
  return root.querySelector(selector);
}

function cloneTemplate(documentRef, templateId)
{
  const template = documentRef.getElementById(templateId);
  return template?.content.firstElementChild?.cloneNode(true) ?? null;
}

function setText(element, value)
{
  if (element)
  {
    element.textContent = value;
  }
}

function setBanner(element, value)
{
  if (!element)
  {
    return;
  }

  element.hidden = !value;
  element.textContent = value || '';
}

function normalizeEffect(effect)
{
  const tags = Array.isArray(effect?.tags)
    ? effect.tags.map((tag) => String(tag || '').trim()).filter(Boolean)
    : [];

  return {
    ...effect,
    id: String(effect?.id || '').trim(),
    displayName: String(effect?.displayName || effect?.id || 'Unnamed Effect').trim(),
    description: String(effect?.description || '').trim(),
    tags,
    stageKind: tags.includes('overlay') ? 'filter' : 'source',
    parameters: Array.isArray(effect?.parameters) ? effect.parameters : [],
  };
}

function normalizeEffects(snapshot)
{
  return (Array.isArray(snapshot?.effects) ? snapshot.effects : [])
    .map((effect) => normalizeEffect(effect))
    .filter((effect) => effect.id)
    .sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));
}

function getPageElements(root)
{
  return {
    page: qs(root, '[data-scenes-page]'),
    notice: qs(root, '[data-banner="notice"]'),
    error: qs(root, '[data-banner="error"]'),
    savedCount: qs(root, '[data-summary="saved"]'),
    curatedCount: qs(root, '[data-summary="curated"]'),
    effectsCount: qs(root, '[data-summary="effects"]'),
    legacyCount: qs(root, '[data-summary="legacy"]'),
    sceneList: qs(root, '[data-region="scene-list"]'),
    startCreate: qs(root, '[data-action="start-create"]'),
    refresh: qs(root, '[data-action="refresh"]'),
    inspectorTitle: qs(root, '[data-inspector="title"]'),
    inspectorSubtitle: qs(root, '[data-inspector="subtitle"]'),
    inspectorStateChip: qs(root, '[data-inspector="state-chip"]'),
    legacyNote: qs(root, '[data-editor="legacy-note"]'),
    form: qs(root, '[data-role="scene-form"]'),
    nameInput: qs(root, '[data-field="display-name"]'),
    keyInput: qs(root, '[data-field="id"]'),
    descriptionInput: qs(root, '[data-field="description"]'),
    tagsInput: qs(root, '[data-field="tags"]'),
    curatedInput: qs(root, '[data-field="curated"]'),
    parameterList: qs(root, '[data-region="parameter-list"]'),
    stageList: qs(root, '[data-region="stage-list"]'),
    duplicate: qs(root, '[data-action="duplicate"]'),
    remove: qs(root, '[data-action="remove"]'),
    validationChip: qs(root, '[data-preview="validation-chip"]'),
    validation: qs(root, '[data-region="validation"]'),
    runtimeControls: qs(root, '[data-region="runtime-controls"]'),
    sceneSpecPreview: qs(root, '[data-preview="scene-spec"]'),
    payloadPreview: qs(root, '[data-preview="payload"]'),
    resolutionNote: qs(root, '[data-preview="resolution-note"]'),
  };
}

function validatePageElements(elements)
{
  for (const [key, value] of Object.entries(elements))
  {
    if (!value)
    {
      throw new Error(`Scene page is missing required element '${key}'.`);
    }
  }
}

function renderEmptyState(documentRef, text)
{
  const empty = cloneTemplate(documentRef, 'scenes-empty-template');
  if (!empty)
  {
    return null;
  }

  empty.textContent = text;
  return empty;
}

function getSelectedEntry(state)
{
  return state.viewModel.savedScenes.find((entry) => entry.entryId === state.selectedEntryId) ?? null;
}

function syncViewModel(state)
{
  state.viewModel = buildSceneManagementViewModel(state.savedScenes, state.curation);

  if (state.selectedEntryId)
  {
    const selected = getSelectedEntry(state);
    if (!selected)
    {
      state.selectedEntryId = '';
      state.editorMode = 'create';
      state.draft = createSceneDraft();
    }
  }
}

function refreshDiagnostics(state)
{
  state.diagnostics = buildSceneDraftDiagnostics(state.draft, state.effectsById, DefaultMillisecondsPerTick);
}

function applyCachedSnapshot(state, snapshot)
{
  state.savedScenes = Array.isArray(snapshot?.savedScenes) ? snapshot.savedScenes : [];
  state.curation = snapshot?.curation || { schemaVersion: 1, curatedSceneIds: [] };
  syncViewModel(state);
}

function applyLiveSnapshot(state, snapshot, selectionHint = state.selectedEntryId)
{
  state.savedScenes = Array.isArray(snapshot?.savedScenes) ? snapshot.savedScenes : [];
  state.curation = snapshot?.curation || { schemaVersion: 1, curatedSceneIds: [] };
  syncViewModel(state);

  if (selectionHint)
  {
    const selected = state.viewModel.savedScenes.find((entry) => entry.entryId === selectionHint) ?? null;
    if (selected)
    {
      selectEntry(state, selected.entryId);
    }
  }

  writeCachedSceneManagementSnapshot({
    savedScenes: state.savedScenes,
    curation: state.curation,
  });
}

function enterCreateMode(state)
{
  state.selectedEntryId = '';
  state.editorMode = 'create';
  state.draft = createSceneDraft();
  state.notice = '';
  state.error = '';
  refreshDiagnostics(state);
}

function selectEntry(state, entryId)
{
  state.selectedEntryId = entryId;
  const selected = getSelectedEntry(state);
  if (!selected)
  {
    return;
  }

  state.editorMode = 'edit';
  state.draft = createSceneDraftFromEntry(selected);
  state.notice = '';
  state.error = '';
  refreshDiagnostics(state);
}

function renderSummary(state)
{
  setText(state.elements.savedCount, String(state.viewModel.savedCount));
  setText(state.elements.curatedCount, String(state.viewModel.curatedCount));
  setText(state.elements.effectsCount, String(state.effects.length));
  setText(state.elements.legacyCount, String(state.viewModel.legacyCount));
  setBanner(state.elements.notice, state.notice);
  setBanner(state.elements.error, state.error);
}

function renderSceneCards(state)
{
  const targetList = state.elements.sceneList;
  targetList.replaceChildren();

  if (state.viewModel.savedScenes.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No saved Scenes yet. Start a new Scene draft and save it through the presets store.');
    if (empty)
    {
      targetList.appendChild(empty);
    }
    return;
  }

  for (const entry of state.viewModel.savedScenes)
  {
    const card = cloneTemplate(state.documentRef, 'scene-card-template');
    if (!card)
    {
      continue;
    }

    card.dataset.entryId = entry.entryId;
    card.classList.toggle('is-selected', state.selectedEntryId === entry.entryId);

    setText(qs(card, '[data-field="title"]'), entry.displayName);
    setText(qs(card, '[data-field="key"]'), entry.id);
    setText(qs(card, '[data-field="summary"]'), entry.summary);
    setText(qs(card, '[data-field="description"]'), entry.description || 'No description.');
    setText(qs(card, '[data-field="tags"]'), entry.tags.length > 0 ? `Tags: ${entry.tags.join(', ')}` : 'No tags.');

    const sourceChip = qs(card, '[data-field="source-chip"]');
    if (sourceChip)
    {
      sourceChip.dataset.source = entry.source;
      sourceChip.textContent = entry.sourceLabel;
    }

    const curatedToggle = qs(card, '[data-action="toggle-curated"]');
    if (curatedToggle)
    {
      curatedToggle.checked = Boolean(entry.curated);
    }

    targetList.appendChild(card);
  }
}

function renderInspectorHeader(state)
{
  const selected = getSelectedEntry(state);
  const isEditing = state.editorMode === 'edit' && Boolean(selected);

  setText(
    state.elements.inspectorTitle,
    isEditing ? state.draft.displayName || selected.displayName || 'Edit Scene' : 'Create a Scene'
  );

  setText(
    state.elements.inspectorSubtitle,
    isEditing
      ? 'Edit the saved Scene spec, stage pipeline, and curation state in one workflow.'
      : 'Define metadata, abstract controls, and ordered stages, then save the generated Scene spec through the presets store.'
  );

  if (isEditing && selected?.source === 'legacy')
  {
    state.elements.inspectorStateChip.dataset.tone = 'legacy';
    state.elements.inspectorStateChip.textContent = 'Legacy composite';
    state.elements.legacyNote.hidden = false;
    state.elements.legacyNote.textContent = 'This Scene was loaded from a legacy composite_effects/ key. Saving it here writes the canonical scenes/ key and removes the legacy copy.';
  }
  else
  {
    state.elements.inspectorStateChip.dataset.tone = 'draft';
    state.elements.inspectorStateChip.textContent = isEditing ? 'Saved Scene' : 'New draft';
    state.elements.legacyNote.hidden = true;
    state.elements.legacyNote.textContent = '';
  }

  state.elements.duplicate.hidden = !isEditing;
  state.elements.remove.hidden = !isEditing;
}

function renderMetaFields(state)
{
  state.elements.nameInput.value = state.draft.displayName;
  state.elements.keyInput.value = state.draft.id;
  state.elements.descriptionInput.value = state.draft.description;
  state.elements.tagsInput.value = state.draft.tagsText;
  state.elements.curatedInput.checked = Boolean(state.draft.curated);
}

function populateParameterTypeSelect(selectElement, selectedType)
{
  selectElement.replaceChildren();
  const documentRef = selectElement.ownerDocument;
  for (const type of ParameterTypes)
  {
    const option = documentRef.createElement('option');
    option.value = type;
    option.textContent = type;
    option.selected = type === selectedType;
    selectElement.appendChild(option);
  }
}

function renderParameterRows(state)
{
  const target = state.elements.parameterList;
  target.replaceChildren();

  if (state.draft.abstractParameters.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No abstract controls yet. Add one to expose user-facing runtime parameters from this Scene.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  state.draft.abstractParameters.forEach((parameter, index) => {
    const row = cloneTemplate(state.documentRef, 'scene-parameter-template');
    if (!row)
    {
      return;
    }

    row.dataset.parameterIndex = String(index);
    setText(qs(row, '[data-field="ordinal"]'), `Control ${index + 1}`);
    setText(qs(row, '[data-field="summary"]'), parameter.displayName ? summarizeAbstractParameter({
      ...parameter,
      choices: [],
      defaultValue: parameter.defaultValue,
      minValue: parameter.minValue,
      maxValue: parameter.maxValue,
      builtInType: parameter.builtInType,
      type: parameter.type,
    }) : 'Define the control metadata and runtime shape.');

    const fieldMap = {
      displayName: qs(row, '[data-param-field="displayName"]'),
      id: qs(row, '[data-param-field="id"]'),
      type: qs(row, '[data-param-field="type"]'),
      icon: qs(row, '[data-param-field="icon"]'),
      unit: qs(row, '[data-param-field="unit"]'),
      minValue: qs(row, '[data-param-field="minValue"]'),
      maxValue: qs(row, '[data-param-field="maxValue"]'),
      defaultValue: qs(row, '[data-param-field="defaultValue"]'),
      builtInType: qs(row, '[data-param-field="builtInType"]'),
      defaultChoice: qs(row, '[data-param-field="defaultChoice"]'),
      choicesText: qs(row, '[data-param-field="choicesText"]'),
    };

    fieldMap.displayName.value = parameter.displayName;
    fieldMap.id.value = parameter.id;
    populateParameterTypeSelect(fieldMap.type, parameter.type);
    fieldMap.icon.value = parameter.icon;
    fieldMap.unit.value = parameter.unit;
    fieldMap.minValue.value = parameter.minValue;
    fieldMap.maxValue.value = parameter.maxValue;
    fieldMap.defaultValue.value = parameter.defaultValue;
    fieldMap.builtInType.value = parameter.builtInType;
    fieldMap.defaultChoice.value = parameter.defaultChoice;
    fieldMap.choicesText.value = parameter.choicesText;

    const showNumericRange = parameter.type === 'Slider' || parameter.type === 'Select';
    const showLookupFields = parameter.type === 'Lookup';
    const showChoices = parameter.type === 'Select' || parameter.type === 'Lookup';

    qs(row, '[data-param-role="min"]').hidden = !showNumericRange;
    qs(row, '[data-param-role="max"]').hidden = !showNumericRange;
    qs(row, '[data-param-role="builtInType"]').hidden = !showLookupFields;
    qs(row, '[data-param-role="defaultChoice"]').hidden = !showLookupFields;
    qs(row, '[data-param-role="choices"]').hidden = !showChoices;

    target.appendChild(row);
  });
}

function buildAllowedEffectsForStage(state, stageIndex)
{
  const expectedKind = stageIndex === 0 ? 'source' : 'filter';
  return state.effects.filter((effect) => effect.stageKind === expectedKind);
}

function renderStageRows(state)
{
  const target = state.elements.stageList;
  target.replaceChildren();

  if (state.draft.stages.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No stages yet. Add a source stage first, then layer filter stages after it.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  state.draft.stages.forEach((stage, index) => {
    const row = cloneTemplate(state.documentRef, 'scene-stage-template');
    if (!row)
    {
      return;
    }

    row.dataset.stageIndex = String(index);
    setText(qs(row, '[data-field="ordinal"]'), `Stage ${index}`);
    setText(qs(row, '[data-field="stage-kind"]'), index === 0 ? 'Source stage' : 'Filter stage');

    const effectSelect = qs(row, '[data-stage-field="effectId"]');
    const allowedEffects = buildAllowedEffectsForStage(state, index);
    const currentEffect = state.effects.find((effect) => effect.id === stage.effectId) ?? null;
    const effectOptions = currentEffect && !allowedEffects.some((effect) => effect.id === currentEffect.id)
      ? [currentEffect, ...allowedEffects]
      : allowedEffects;

    effectSelect.replaceChildren();
    const emptyOption = state.documentRef.createElement('option');
    emptyOption.value = '';
    emptyOption.textContent = index === 0 ? 'Select a source effect' : 'Select a filter effect';
    emptyOption.selected = !stage.effectId;
    effectSelect.appendChild(emptyOption);

    for (const effect of effectOptions)
    {
      const option = state.documentRef.createElement('option');
      option.value = effect.id;
      option.textContent = `${effect.displayName} (${effect.id})`;
      option.selected = effect.id === stage.effectId;
      effectSelect.appendChild(option);
    }

    const effectHint = qs(row, '[data-stage-field="effect-hint"]');
    setText(
      effectHint,
      currentEffect
        ? currentEffect.description || `${currentEffect.parameters.length} parameter${currentEffect.parameters.length === 1 ? '' : 's'} advertised by the live effect catalog.`
        : index === 0
          ? 'Choose a source-stage effect for the root of the Scene.'
          : 'Choose a filter or overlay-style effect for this stage.'
    );

    const parametersText = qs(row, '[data-stage-field="parametersText"]');
    parametersText.value = stage.parametersText;

    const moveUp = qs(row, '[data-action="move-stage-up"]');
    const moveDown = qs(row, '[data-action="move-stage-down"]');
    const remove = qs(row, '[data-action="remove-stage"]');
    moveUp.disabled = index === 0;
    moveDown.disabled = index === state.draft.stages.length - 1;
    remove.disabled = state.draft.stages.length === 1;

    target.appendChild(row);
  });
}

function renderValidation(state)
{
  const target = state.elements.validation;
  target.replaceChildren();

  if (state.diagnostics.buildError)
  {
    state.elements.validationChip.dataset.tone = 'warm';
    state.elements.validationChip.textContent = 'Draft issue';
    const errorBox = renderEmptyState(state.documentRef, state.diagnostics.buildError);
    if (errorBox)
    {
      target.appendChild(errorBox);
    }
    return;
  }

  if (!state.diagnostics.spec)
  {
    state.elements.validationChip.dataset.tone = 'warm';
    state.elements.validationChip.textContent = 'Needs attention';
    const empty = renderEmptyState(state.documentRef, 'Build the Scene draft into a valid spec to see validation results.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  if (state.diagnostics.validation.valid)
  {
    state.elements.validationChip.dataset.tone = 'success';
    state.elements.validationChip.textContent = 'Valid';
    const success = renderEmptyState(
      state.documentRef,
      `Validated against ${state.effects.length} live effect registrations. Stage ordering, effect ids, lookup refs, and expression references all check out.`
    );
    if (success)
    {
      target.appendChild(success);
    }
    return;
  }

  state.elements.validationChip.dataset.tone = 'warm';
  state.elements.validationChip.textContent = 'Needs attention';
  const list = state.documentRef.createElement('ul');
  list.className = 'scenes-validation-list';
  for (const issue of state.diagnostics.validation.issues)
  {
    const item = state.documentRef.createElement('li');
    const path = state.documentRef.createElement('strong');
    path.className = 'scenes-validation-path';
    path.textContent = issue.path;
    const message = state.documentRef.createElement('span');
    message.textContent = issue.message;
    item.append(path, message);
    list.appendChild(item);
  }

  target.appendChild(list);
}

function buildSelectChoices(parameter)
{
  if (parameter.type === 'Lookup')
  {
    return (resolveLookupChoices(parameter) ?? []).map((choice, index) => ({
      value: String(index),
      label: choice.displayName,
    }));
  }

  if (parameter.type === 'Select' && Array.isArray(parameter.choices) && parameter.choices.length > 0)
  {
    return parameter.choices.map((choice) => ({
      value: String(choice.value),
      label: choice.displayName,
    }));
  }

  if (parameter.type === 'Select'
      && Number.isFinite(parameter.minValue)
      && Number.isFinite(parameter.maxValue)
      && (parameter.maxValue - parameter.minValue) <= 12)
  {
    const options = [];
    for (let value = Number(parameter.minValue); value <= Number(parameter.maxValue); value += 1)
    {
      options.push({ value: String(value), label: String(value) });
    }
    return options;
  }

  return [];
}

function renderRuntimeControls(state)
{
  const target = state.elements.runtimeControls;
  target.replaceChildren();

  if (!state.diagnostics.spec || state.diagnostics.buildError)
  {
    const empty = renderEmptyState(state.documentRef, 'Runtime controls preview appears once the Scene draft can be built into a spec.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  if (!Array.isArray(state.diagnostics.spec.abstractParameters) || state.diagnostics.spec.abstractParameters.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'This Scene exposes no abstract controls. It resolves directly from fixed stage parameters.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  for (const parameter of state.diagnostics.spec.abstractParameters)
  {
    const card = state.documentRef.createElement('article');
    card.className = 'scenes-preview-card';

    const title = state.documentRef.createElement('strong');
    title.textContent = parameter.displayName;
    const subtitle = state.documentRef.createElement('p');
    subtitle.className = 'scenes-inline-note';
    subtitle.textContent = summarizeAbstractParameter(parameter);
    card.append(title, subtitle);

    const wrap = state.documentRef.createElement('div');
    wrap.className = 'scenes-preview-control';

    const currentValue = state.diagnostics.abstractValues[parameter.id];
    if (parameter.type === 'Slider')
    {
      const input = state.documentRef.createElement('input');
      input.type = 'range';
      input.disabled = true;
      input.min = String(parameter.minValue);
      input.max = String(parameter.maxValue);
      input.step = '0.01';
      input.value = String(currentValue);
      const readout = state.documentRef.createElement('span');
      readout.className = 'scenes-inline-note';
      readout.textContent = `${currentValue}${parameter.unit ? ` ${parameter.unit}` : ''}`;
      wrap.append(input, readout);
    }
    else if (parameter.type === 'Toggle')
    {
      const input = state.documentRef.createElement('input');
      input.type = 'checkbox';
      input.disabled = true;
      input.checked = Boolean(currentValue);
      wrap.appendChild(input);
    }
    else if (parameter.type === 'Select' || parameter.type === 'Lookup')
    {
      const select = state.documentRef.createElement('select');
      select.disabled = true;
      for (const choice of buildSelectChoices(parameter))
      {
        const option = state.documentRef.createElement('option');
        option.value = choice.value;
        option.textContent = choice.label;
        option.selected = choice.value === String(currentValue);
        select.appendChild(option);
      }
      wrap.appendChild(select);
    }
    else
    {
      const input = state.documentRef.createElement('input');
      input.type = 'text';
      input.disabled = true;
      input.value = String(currentValue ?? '');
      wrap.appendChild(input);
    }

    card.appendChild(wrap);
    target.appendChild(card);
  }
}

function renderJsonPreviews(state)
{
  state.elements.sceneSpecPreview.textContent = state.diagnostics.spec
    ? JSON.stringify(state.diagnostics.spec, null, 2)
    : '// Build a valid Scene draft to preview the generated spec.';

  if (state.diagnostics.resolvedStages)
  {
    state.elements.payloadPreview.textContent = JSON.stringify({
      effectStages: serializeResolvedStagesForPayload(state.diagnostics.resolvedStages),
    }, null, 2);
    state.elements.resolutionNote.textContent = state.diagnostics.usesMillisecondsPerTick
      ? `Resolution uses ms_per_tick = ${DefaultMillisecondsPerTick}.`
      : 'Resolved from default abstract values.';
    return;
  }

  state.elements.payloadPreview.textContent = state.diagnostics.resolutionError
    ? `// ${state.diagnostics.resolutionError}`
    : '// Resolve preview appears once the generated Scene spec validates.';
  state.elements.resolutionNote.textContent = state.diagnostics.usesMillisecondsPerTick
    ? `This Scene references ms_per_tick. Resolution preview uses ${DefaultMillisecondsPerTick} ms.`
    : '';
}

function renderDerivedPanels(state)
{
  refreshDiagnostics(state);
  renderInspectorHeader(state);
  renderValidation(state);
  renderRuntimeControls(state);
  renderJsonPreviews(state);
}

function renderInspector(state)
{
  renderInspectorHeader(state);
  renderMetaFields(state);
  renderParameterRows(state);
  renderStageRows(state);
  renderDerivedPanels(state);
}

function render(state)
{
  renderSummary(state);
  renderSceneCards(state);
  renderInspector(state);
  state.elements.page.hidden = false;
}

function buildNextCuration(state, sceneId, curated)
{
  const nextIds = new Set(state.curation.curatedSceneIds || []);
  if (curated)
  {
    nextIds.add(sceneId);
  }
  else
  {
    nextIds.delete(sceneId);
  }

  return {
    schemaVersion: 1,
    curatedSceneIds: [...nextIds],
  };
}

async function refreshFromDevice(state, selectionHint = state.selectedEntryId)
{
  const [sceneSnapshot, effectSnapshot] = await Promise.all([
    loadSceneManagementSnapshot(state.api),
    state.api.effects.catalog.get(),
  ]);

  state.effects = normalizeEffects(effectSnapshot);
  state.effectsById = createEffectCatalogIndex(state.effects);
  applyLiveSnapshot(state, sceneSnapshot, selectionHint);
  refreshDiagnostics(state);
  return sceneSnapshot;
}

async function handleCuratedToggle(state, entryId, curated)
{
  const entry = state.viewModel.savedScenes.find((candidate) => candidate.entryId === entryId) ?? null;
  if (!entry)
  {
    return;
  }

  try
  {
    await saveSceneCuration(state.api, buildNextCuration(state, entry.id, curated));
    await refreshFromDevice(state, entryId);
    state.notice = curated
      ? `${entry.displayName} is now curated for Home.`
      : `${entry.displayName} was removed from the curated Scene set.`;
    state.error = '';
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to update Scene curation.';
    state.notice = '';
  }

  render(state);
}

async function handleSave(state)
{
  refreshDiagnostics(state);
  const selected = getSelectedEntry(state);
  if (state.diagnostics.buildError)
  {
    state.error = state.diagnostics.buildError;
    state.notice = '';
    render(state);
    return;
  }

  if (!state.diagnostics.validation.valid || !state.diagnostics.spec)
  {
    state.error = 'Only valid Scene specs can be saved.';
    state.notice = '';
    render(state);
    return;
  }

  try
  {
    const payload = await saveScene(state.api, state.diagnostics.spec, {
      previousId: selected?.id || null,
      legacyId: selected?.source === 'legacy' ? selected.id : '',
    });

    const nextCuration = buildNextCuration(state, payload.id, Boolean(state.draft.curated));
    if (selected && selected.id !== payload.id)
    {
      nextCuration.curatedSceneIds = nextCuration.curatedSceneIds.filter((value) => value !== selected.id);
    }

    await saveSceneCuration(state.api, nextCuration);
    await refreshFromDevice(state, `saved:${payload.id}`);
    selectEntry(state, `saved:${payload.id}`);

    state.notice = selected
      ? `Scene '${payload.displayName}' was updated.`
      : `Scene '${payload.displayName}' was created.`;
    state.error = '';
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to save the Scene.';
    state.notice = '';
  }

  render(state);
}

async function handleDelete(state)
{
  const selected = getSelectedEntry(state);
  if (!selected)
  {
    return;
  }

  const confirmed = state.windowRef?.confirm?.(`Delete Scene '${selected.displayName}'?`) ?? true;
  if (!confirmed)
  {
    return;
  }

  try
  {
    await deleteScene(state.api, selected.id, selected.source === 'legacy' ? selected.id : '');
    await saveSceneCuration(state.api, buildNextCuration(state, selected.id, false));
    enterCreateMode(state);
    await refreshFromDevice(state, '');
    state.notice = `Scene '${selected.displayName}' was removed.`;
    state.error = '';
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to delete the Scene.';
    state.notice = '';
  }

  render(state);
}

function moveStage(state, fromIndex, toIndex)
{
  if (toIndex < 0 || toIndex >= state.draft.stages.length)
  {
    return;
  }

  const nextStages = [...state.draft.stages];
  const [moved] = nextStages.splice(fromIndex, 1);
  nextStages.splice(toIndex, 0, moved);
  state.draft = {
    ...state.draft,
    stages: nextStages,
  };
}

function updateParameterField(state, index, field, value)
{
  const nextParameters = [...state.draft.abstractParameters];
  if (!nextParameters[index])
  {
    return;
  }

  nextParameters[index] = {
    ...nextParameters[index],
    [field]: value,
  };

  if (field === 'type')
  {
    nextParameters[index] = createAbstractParameterDraft({
      ...nextParameters[index],
      type: value,
      id: nextParameters[index].id,
      displayName: nextParameters[index].displayName,
      icon: nextParameters[index].icon,
      unit: nextParameters[index].unit,
    });
  }

  state.draft = {
    ...state.draft,
    abstractParameters: nextParameters,
  };
}

function updateStageField(state, index, field, value)
{
  const nextStages = [...state.draft.stages];
  if (!nextStages[index])
  {
    return;
  }

  nextStages[index] = {
    ...nextStages[index],
    [field]: value,
  };

  state.draft = {
    ...state.draft,
    stages: nextStages,
  };
}

function wireEvents(state)
{
  state.elements.startCreate.addEventListener('click', () => {
    enterCreateMode(state);
    render(state);
  });

  state.elements.refresh.addEventListener('click', async () => {
    try
    {
      await refreshFromDevice(state);
      state.notice = 'Scene list refreshed from the device.';
      state.error = '';
    }
    catch (error)
    {
      state.error = error instanceof Error ? error.message : 'Unable to refresh scenes.';
      state.notice = '';
    }

    render(state);
  });

  state.elements.form.addEventListener('submit', async (event) => {
    event.preventDefault();
    await handleSave(state);
  });

  state.elements.form.addEventListener('input', (event) => {
    const target = event.target instanceof Element ? event.target : null;
    if (!target)
    {
      return;
    }

    if (target === state.elements.nameInput)
    {
      state.draft = { ...state.draft, displayName: state.elements.nameInput.value };
      renderDerivedPanels(state);
      return;
    }

    if (target === state.elements.keyInput)
    {
      state.draft = { ...state.draft, id: state.elements.keyInput.value };
      renderDerivedPanels(state);
      return;
    }

    if (target === state.elements.descriptionInput)
    {
      state.draft = { ...state.draft, description: state.elements.descriptionInput.value };
      renderDerivedPanels(state);
      return;
    }

    if (target === state.elements.tagsInput)
    {
      state.draft = { ...state.draft, tagsText: state.elements.tagsInput.value };
      renderDerivedPanels(state);
      return;
    }

    const parameterCard = target.closest('[data-parameter-index]');
    if (parameterCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement))
    {
      const field = target.getAttribute('data-param-field');
      if (field)
      {
        updateParameterField(state, Number(parameterCard.getAttribute('data-parameter-index')), field, target.value);
        renderDerivedPanels(state);
      }
      return;
    }

    const stageCard = target.closest('[data-stage-index]');
    if (stageCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement))
    {
      const field = target.getAttribute('data-stage-field');
      if (field)
      {
        updateStageField(state, Number(stageCard.getAttribute('data-stage-index')), field, target.value);
        renderDerivedPanels(state);
      }
    }
  });

  state.elements.form.addEventListener('change', (event) => {
    const target = event.target instanceof Element ? event.target : null;
    if (!target)
    {
      return;
    }

    if (target === state.elements.curatedInput)
    {
      state.draft = { ...state.draft, curated: Boolean(state.elements.curatedInput.checked) };
      renderDerivedPanels(state);
      return;
    }

    const parameterCard = target.closest('[data-parameter-index]');
    if (parameterCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement || target instanceof state.windowRef.HTMLSelectElement))
    {
      const field = target.getAttribute('data-param-field');
      if (field)
      {
        updateParameterField(state, Number(parameterCard.getAttribute('data-parameter-index')), field, target.value);
        renderInspector(state);
      }
      return;
    }

    const stageCard = target.closest('[data-stage-index]');
    if (stageCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement || target instanceof state.windowRef.HTMLSelectElement))
    {
      const field = target.getAttribute('data-stage-field');
      if (field)
      {
        updateStageField(state, Number(stageCard.getAttribute('data-stage-index')), field, target.value);
        renderInspector(state);
      }
    }
  });

  state.elements.form.addEventListener('click', async (event) => {
    const actionTarget = event.target instanceof Element ? event.target.closest('[data-action]') : null;
    const action = actionTarget?.getAttribute('data-action');
    if (!action)
    {
      return;
    }

    if (action === 'add-parameter')
    {
      state.draft = {
        ...state.draft,
        abstractParameters: [...state.draft.abstractParameters, createAbstractParameterDraft()],
      };
      renderInspector(state);
      return;
    }

    if (action === 'add-stage')
    {
      state.draft = {
        ...state.draft,
        stages: [...state.draft.stages, createStageDraft()],
      };
      renderInspector(state);
      return;
    }

    if (action === 'reset')
    {
      const selected = getSelectedEntry(state);
      state.draft = selected ? createSceneDraftFromEntry(selected) : createSceneDraft();
      state.notice = '';
      state.error = '';
      render(state);
      return;
    }

    if (action === 'duplicate')
    {
      const selected = getSelectedEntry(state);
      if (!selected)
      {
        return;
      }

      state.editorMode = 'create';
      state.selectedEntryId = '';
      state.draft = createDuplicateSceneDraft(selected, state.savedScenes);
      state.notice = `Duplicating '${selected.displayName}' into a new draft.`;
      state.error = '';
      render(state);
      return;
    }

    if (action === 'remove')
    {
      await handleDelete(state);
      return;
    }

    const parameterCard = actionTarget.closest('[data-parameter-index]');
    if (parameterCard && action === 'remove-parameter')
    {
      const index = Number(parameterCard.getAttribute('data-parameter-index'));
      state.draft = {
        ...state.draft,
        abstractParameters: state.draft.abstractParameters.filter((_, candidateIndex) => candidateIndex !== index),
      };
      renderInspector(state);
      return;
    }

    const stageCard = actionTarget.closest('[data-stage-index]');
    if (stageCard)
    {
      const index = Number(stageCard.getAttribute('data-stage-index'));
      if (action === 'remove-stage')
      {
        state.draft = {
          ...state.draft,
          stages: state.draft.stages.filter((_, candidateIndex) => candidateIndex !== index),
        };
        if (state.draft.stages.length === 0)
        {
          state.draft = {
            ...state.draft,
            stages: [createStageDraft()],
          };
        }
        renderInspector(state);
        return;
      }

      if (action === 'move-stage-up')
      {
        moveStage(state, index, index - 1);
        renderInspector(state);
        return;
      }

      if (action === 'move-stage-down')
      {
        moveStage(state, index, index + 1);
        renderInspector(state);
      }
    }
  });

  state.elements.page.addEventListener('click', (event) => {
    const actionTarget = event.target instanceof Element ? event.target.closest('[data-action]') : null;
    const card = event.target instanceof Element ? event.target.closest('[data-entry-id]') : null;
    const entryId = card?.getAttribute('data-entry-id') || '';

    if (actionTarget?.getAttribute('data-action') === 'inspect' && entryId)
    {
      selectEntry(state, entryId);
      render(state);
      return;
    }

    if (entryId && !actionTarget)
    {
      selectEntry(state, entryId);
      render(state);
    }
  });

  state.elements.page.addEventListener('change', async (event) => {
    const target = event.target instanceof Element ? event.target : null;
    const toggle = target?.closest('[data-action="toggle-curated"]');
    const card = target?.closest('[data-entry-id]');
    const entryId = card?.getAttribute('data-entry-id') || '';

    if (!toggle || !entryId || !(toggle instanceof state.windowRef.HTMLInputElement))
    {
      return;
    }

    await handleCuratedToggle(state, entryId, toggle.checked);
  });
}

async function initializeScenePage(documentRef = document)
{
  const root = getPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  const elements = getPageElements(root);
  validatePageElements(elements);

  const state = {
    api: await createApi(),
    documentRef,
    windowRef: documentRef.defaultView ?? window,
    elements,
    effects: [],
    effectsById: new Map(),
    savedScenes: [],
    curation: { schemaVersion: 1, curatedSceneIds: [] },
    viewModel: buildSceneManagementViewModel(),
    selectedEntryId: '',
    editorMode: 'create',
    draft: createSceneDraft(),
    diagnostics: buildSceneDraftDiagnostics(createSceneDraft(), new Map(), DefaultMillisecondsPerTick),
    notice: '',
    error: '',
  };

  const cachedSnapshot = readCachedSceneManagementSnapshot();
  if (cachedSnapshot)
  {
    applyCachedSnapshot(state, cachedSnapshot);
    state.notice = 'Hydrated saved Scenes from browser cache before live refresh.';
  }

  refreshDiagnostics(state);
  wireEvents(state);
  render(state);

  try
  {
    const liveSnapshot = await refreshFromDevice(state);
    if (liveSnapshot.issues.length > 0)
    {
      state.notice = liveSnapshot.issues.join(' ');
    }
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to load Scene management data.';
  }

  render(state);
}

initializeScenePage();