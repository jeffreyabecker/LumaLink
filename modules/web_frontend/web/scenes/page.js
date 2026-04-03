import '@shell/styles.css';
import '@modules/web_frontend/scenes/page.css';

import { createApi } from '@shell/api/index.js';
import { resolveLookupChoices } from '@modules/web_frontend/composite-parser/builtins.js';
import { createEffectCatalogIndex } from '@modules/web_frontend/composite-parser/validation.js';
import { serializeResolvedStagesForPayload } from '@modules/web_frontend/composite-parser/resolver.js';
import {
  buildSceneDraftDiagnostics,
  createAbstractParameterDraft,
  createDuplicateSceneDraft,
  createStageDraft,
  summarizeAbstractParameter,
} from '@modules/web_frontend/scenes/model.js';
import {
  createEmptySceneManagementViewModel,
  createSceneManagementController,
  getSelectedSceneEntry,
} from '@modules/web_frontend/settings/scenes/workflow.js';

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
    inspectorEmpty: qs(root, '[data-inspector="empty"]'),
    inspectorDerived: qs(root, '[data-inspector="derived"]'),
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

function getWorkflowState(state)
{
  return state.controller.state;
}

function getViewModel(state)
{
  return getWorkflowState(state).viewModel ?? createEmptySceneManagementViewModel();
}

function getEffects(state)
{
  return Array.isArray(getWorkflowState(state).effects) ? getWorkflowState(state).effects : [];
}

function getSelectedEntry(state)
{
  const workflowState = getWorkflowState(state);
  return getSelectedSceneEntry(workflowState.snapshot, workflowState.selectionKey);
}

function getDiagnostics(state)
{
  const workflowState = getWorkflowState(state);
  if (!workflowState.draft)
  {
    return {
      spec: null,
      buildError: '',
      validation: { valid: false, issues: [] },
      abstractValues: {},
      resolvedStages: null,
      resolutionError: '',
      usesMillisecondsPerTick: false,
    };
  }

  return buildSceneDraftDiagnostics(
    workflowState.draft,
    createEffectCatalogIndex(getEffects(state)),
    DefaultMillisecondsPerTick
  );
}

function renderSummary(state)
{
  const workflowState = getWorkflowState(state);
  const viewModel = getViewModel(state);

  setText(state.elements.savedCount, String(viewModel.savedCount ?? 0));
  setText(state.elements.curatedCount, String(viewModel.curatedCount ?? 0));
  setText(state.elements.effectsCount, String(getEffects(state).length));
  setText(state.elements.legacyCount, String(viewModel.legacyCount ?? 0));
  setBanner(state.elements.notice, workflowState.notice);
  setBanner(state.elements.error, workflowState.error);
}

function buildSceneCardSummary(entry)
{
  const parts = [entry.summary];
  if (entry.tags.length > 0)
  {
    parts.push(`Tags: ${entry.tags.join(', ')}`);
  }

  return parts.filter(Boolean).join(' · ');
}

function renderSceneCards(state)
{
  const workflowState = getWorkflowState(state);
  const viewModel = getViewModel(state);
  const targetList = state.elements.sceneList;
  targetList.replaceChildren();

  if (viewModel.savedScenes.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No saved Scenes yet. Add one to start building a Scene spec.');
    if (empty)
    {
      targetList.appendChild(empty);
    }
    return;
  }

  for (const entry of viewModel.savedScenes)
  {
    const card = cloneTemplate(state.documentRef, 'scene-card-template');
    if (!card)
    {
      continue;
    }

    card.dataset.entryId = entry.entryId;
    card.classList.toggle('is-selected', workflowState.selectionKey === entry.entryId);
    setText(qs(card, '[data-field="title"]'), entry.displayName);
    setText(qs(card, '[data-field="key"]'), entry.id);
    setText(qs(card, '[data-field="summary"]'), buildSceneCardSummary(entry));

    const sourceChip = qs(card, '[data-field="source-chip"]');
    if (sourceChip)
    {
      sourceChip.dataset.source = entry.source;
      sourceChip.textContent = entry.sourceLabel;
    }

    const curationChip = qs(card, '[data-field="curation-chip"]');
    if (curationChip)
    {
      curationChip.hidden = !entry.curated;
      curationChip.dataset.tone = 'curated';
    }

    targetList.appendChild(card);
  }
}

function renderInspectorHeader(state)
{
  const workflowState = getWorkflowState(state);
  const selectedEntry = getSelectedEntry(state);

  if (workflowState.mode === 'empty')
  {
    setText(state.elements.inspectorTitle, 'Select a Scene');
    setText(state.elements.inspectorSubtitle, 'Choose a saved record or start a new draft from the library.');
    state.elements.inspectorStateChip.dataset.tone = 'default';
    state.elements.inspectorStateChip.textContent = 'Empty';
    state.elements.legacyNote.hidden = true;
    state.elements.legacyNote.textContent = '';
    state.elements.duplicate.hidden = true;
    state.elements.remove.hidden = true;
    return;
  }

  const isEditing = workflowState.mode === 'edit' && Boolean(selectedEntry);
  setText(state.elements.inspectorTitle, isEditing ? selectedEntry.displayName : 'New Scene');
  setText(
    state.elements.inspectorSubtitle,
    isEditing
      ? 'Edit metadata, curation, abstract controls, and stage order in one workflow.'
      : 'Build a new Scene draft, validate it, and save the generated spec.'
  );

  if (isEditing && selectedEntry?.source === 'legacy')
  {
    state.elements.inspectorStateChip.dataset.tone = 'legacy';
    state.elements.inspectorStateChip.textContent = 'Legacy';
    state.elements.legacyNote.hidden = false;
    state.elements.legacyNote.textContent = 'Saving this record writes the canonical scenes/ key and removes the legacy composite key.';
  }
  else
  {
    state.elements.inspectorStateChip.dataset.tone = isEditing ? 'success' : 'draft';
    state.elements.inspectorStateChip.textContent = isEditing ? 'Saved' : 'New draft';
    state.elements.legacyNote.hidden = true;
    state.elements.legacyNote.textContent = '';
  }

  state.elements.duplicate.hidden = !isEditing;
  state.elements.remove.hidden = !isEditing;
}

function renderMetaFields(state)
{
  const draft = getWorkflowState(state).draft;
  state.elements.nameInput.value = draft?.displayName || '';
  state.elements.keyInput.value = draft?.id || '';
  state.elements.descriptionInput.value = draft?.description || '';
  state.elements.tagsInput.value = draft?.tagsText || '';
  state.elements.curatedInput.checked = Boolean(draft?.curated);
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
  const draft = getWorkflowState(state).draft;
  target.replaceChildren();

  if (!Array.isArray(draft?.abstractParameters) || draft.abstractParameters.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No abstract controls yet. Add one to expose runtime-facing controls from this Scene.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  draft.abstractParameters.forEach((parameter, index) => {
    const row = cloneTemplate(state.documentRef, 'scene-parameter-template');
    if (!row)
    {
      return;
    }

    row.dataset.parameterIndex = String(index);
    setText(qs(row, '[data-field="ordinal"]'), `Control ${index + 1}`);
    setText(
      qs(row, '[data-field="summary"]'),
      parameter.displayName
        ? summarizeAbstractParameter({
          ...parameter,
          choices: [],
          defaultValue: parameter.defaultValue,
          minValue: parameter.minValue,
          maxValue: parameter.maxValue,
          builtInType: parameter.builtInType,
          type: parameter.type,
        })
        : 'Define the control metadata and runtime shape.'
    );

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
  return getEffects(state).filter((effect) => effect.stageKind === expectedKind);
}

function renderStageRows(state)
{
  const target = state.elements.stageList;
  const draft = getWorkflowState(state).draft;
  target.replaceChildren();

  if (!Array.isArray(draft?.stages) || draft.stages.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No stages yet. Add a source stage first, then layer filter stages after it.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  draft.stages.forEach((stage, index) => {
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
    const currentEffect = getEffects(state).find((effect) => effect.id === stage.effectId) ?? null;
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
        ? currentEffect.description || `${currentEffect.parameters.length} parameter${currentEffect.parameters.length === 1 ? '' : 's'} in the live effect catalog.`
        : index === 0
          ? 'Choose a source-stage effect for the root of the Scene.'
          : 'Choose a filter or overlay-style effect for this stage.'
    );

    const parametersText = qs(row, '[data-stage-field="parametersText"]');
    parametersText.value = stage.parametersText;

    qs(row, '[data-action="move-stage-up"]').disabled = index === 0;
    qs(row, '[data-action="move-stage-down"]').disabled = index === draft.stages.length - 1;
    qs(row, '[data-action="remove-stage"]').disabled = draft.stages.length === 1;

    target.appendChild(row);
  });
}

function renderValidation(state, diagnostics)
{
  const target = state.elements.validation;
  target.replaceChildren();

  if (diagnostics.buildError)
  {
    state.elements.validationChip.dataset.tone = 'warm';
    state.elements.validationChip.textContent = 'Draft issue';
    const errorBox = renderEmptyState(state.documentRef, diagnostics.buildError);
    if (errorBox)
    {
      target.appendChild(errorBox);
    }
    return;
  }

  if (!diagnostics.spec)
  {
    state.elements.validationChip.dataset.tone = 'warm';
    state.elements.validationChip.textContent = 'Needs attention';
    const empty = renderEmptyState(state.documentRef, 'Build a valid Scene draft to see validation results.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  if (diagnostics.validation.valid)
  {
    state.elements.validationChip.dataset.tone = 'success';
    state.elements.validationChip.textContent = 'Valid';
    const success = renderEmptyState(
      state.documentRef,
      `Validated against ${getEffects(state).length} live effect registrations. Stage ordering, effect ids, lookup refs, and expression references all check out.`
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
  for (const issue of diagnostics.validation.issues)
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

function renderRuntimeControls(state, diagnostics)
{
  const target = state.elements.runtimeControls;
  target.replaceChildren();

  if (!diagnostics.spec || diagnostics.buildError)
  {
    const empty = renderEmptyState(state.documentRef, 'Runtime controls preview appears once the Scene draft can be built into a spec.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  if (!Array.isArray(diagnostics.spec.abstractParameters) || diagnostics.spec.abstractParameters.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'This Scene exposes no abstract controls. It resolves directly from fixed stage parameters.');
    if (empty)
    {
      target.appendChild(empty);
    }
    return;
  }

  for (const parameter of diagnostics.spec.abstractParameters)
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

    const currentValue = diagnostics.abstractValues[parameter.id];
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

function renderJsonPreviews(state, diagnostics)
{
  state.elements.sceneSpecPreview.textContent = diagnostics.spec
    ? JSON.stringify(diagnostics.spec, null, 2)
    : '// Build a valid Scene draft to preview the generated spec.';

  if (diagnostics.resolvedStages)
  {
    state.elements.payloadPreview.textContent = JSON.stringify({
      effectStages: serializeResolvedStagesForPayload(diagnostics.resolvedStages),
    }, null, 2);
    state.elements.resolutionNote.textContent = diagnostics.usesMillisecondsPerTick
      ? `Resolution uses ms_per_tick = ${DefaultMillisecondsPerTick}.`
      : 'Resolved from default abstract values.';
    return;
  }

  state.elements.payloadPreview.textContent = diagnostics.resolutionError
    ? `// ${diagnostics.resolutionError}`
    : '// Resolve preview appears once the generated Scene spec validates.';
  state.elements.resolutionNote.textContent = diagnostics.usesMillisecondsPerTick
    ? `This Scene references ms_per_tick. Resolution preview uses ${DefaultMillisecondsPerTick} ms.`
    : '';
}

function renderInspector(state)
{
  const workflowState = getWorkflowState(state);
  renderInspectorHeader(state);

  if (workflowState.mode === 'empty')
  {
    state.elements.form.hidden = true;
    state.elements.inspectorDerived.hidden = true;
    state.elements.inspectorEmpty.hidden = false;
    return;
  }

  state.elements.form.hidden = false;
  state.elements.inspectorDerived.hidden = false;
  state.elements.inspectorEmpty.hidden = true;

  renderMetaFields(state);
  renderParameterRows(state);
  renderStageRows(state);

  const diagnostics = getDiagnostics(state);
  renderValidation(state, diagnostics);
  renderRuntimeControls(state, diagnostics);
  renderJsonPreviews(state, diagnostics);
}

function render(state)
{
  renderSummary(state);
  renderSceneCards(state);
  renderInspector(state);
  state.elements.page.hidden = false;
  state.root.setAttribute('aria-busy', state.controller.store.status === 'processing' ? 'true' : 'false');
}

function patchDraftArrayItem(items, index, patch)
{
  if (!Array.isArray(items) || !items[index])
  {
    return items;
  }

  const nextItems = [...items];
  nextItems[index] = {
    ...nextItems[index],
    ...patch,
  };
  return nextItems;
}

function moveDraftStage(stages, fromIndex, toIndex)
{
  if (!Array.isArray(stages) || toIndex < 0 || toIndex >= stages.length)
  {
    return stages;
  }

  const nextStages = [...stages];
  const [moved] = nextStages.splice(fromIndex, 1);
  nextStages.splice(toIndex, 0, moved);
  return nextStages;
}

function bindEvents(state)
{
  state.elements.startCreate.addEventListener('click', () => {
    void state.controller.dispatch('startCreate');
  });

  state.elements.refresh.addEventListener('click', async () => {
    await state.controller.dispatch('clearBanner');
    await state.controller.dispatch('loadSnapshot', { reason: 'manual' });
  });

  state.elements.form.addEventListener('submit', (event) => {
    event.preventDefault();
    void state.controller.dispatch('saveDraft');
  });

  state.elements.form.addEventListener('input', (event) => {
    const target = event.target instanceof Element ? event.target : null;
    if (!target)
    {
      return;
    }

    if (target === state.elements.nameInput)
    {
      void state.controller.dispatch('patchDraft', { displayName: state.elements.nameInput.value });
      return;
    }

    if (target === state.elements.keyInput)
    {
      void state.controller.dispatch('patchDraft', { id: state.elements.keyInput.value });
      return;
    }

    if (target === state.elements.descriptionInput)
    {
      void state.controller.dispatch('patchDraft', { description: state.elements.descriptionInput.value });
      return;
    }

    if (target === state.elements.tagsInput)
    {
      void state.controller.dispatch('patchDraft', { tagsText: state.elements.tagsInput.value });
      return;
    }

    const parameterCard = target.closest('[data-parameter-index]');
    if (parameterCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement))
    {
      const field = target.getAttribute('data-param-field');
      if (field)
      {
        const index = Number(parameterCard.getAttribute('data-parameter-index'));
        void state.controller.dispatch('patchDraft', (draft) => ({
          ...draft,
          abstractParameters: patchDraftArrayItem(draft.abstractParameters, index, { [field]: target.value }),
        }));
      }
      return;
    }

    const stageCard = target.closest('[data-stage-index]');
    if (stageCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement))
    {
      const field = target.getAttribute('data-stage-field');
      if (field)
      {
        const index = Number(stageCard.getAttribute('data-stage-index'));
        void state.controller.dispatch('patchDraft', (draft) => ({
          ...draft,
          stages: patchDraftArrayItem(draft.stages, index, { [field]: target.value }),
        }));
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
      void state.controller.dispatch('patchDraft', { curated: Boolean(state.elements.curatedInput.checked) });
      return;
    }

    const parameterCard = target.closest('[data-parameter-index]');
    if (parameterCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement || target instanceof state.windowRef.HTMLSelectElement))
    {
      const field = target.getAttribute('data-param-field');
      if (field)
      {
        const index = Number(parameterCard.getAttribute('data-parameter-index'));
        if (field === 'type')
        {
          void state.controller.dispatch('patchDraft', (draft) => {
            const current = draft.abstractParameters[index] || createAbstractParameterDraft();
            const nextParameter = createAbstractParameterDraft({
              ...current,
              type: target.value,
              id: current.id,
              displayName: current.displayName,
              icon: current.icon,
              unit: current.unit,
            });
            const nextParameters = [...draft.abstractParameters];
            nextParameters[index] = nextParameter;
            return {
              ...draft,
              abstractParameters: nextParameters,
            };
          });
          return;
        }

        void state.controller.dispatch('patchDraft', (draft) => ({
          ...draft,
          abstractParameters: patchDraftArrayItem(draft.abstractParameters, index, { [field]: target.value }),
        }));
      }
      return;
    }

    const stageCard = target.closest('[data-stage-index]');
    if (stageCard && (target instanceof state.windowRef.HTMLInputElement || target instanceof state.windowRef.HTMLTextAreaElement || target instanceof state.windowRef.HTMLSelectElement))
    {
      const field = target.getAttribute('data-stage-field');
      if (field)
      {
        const index = Number(stageCard.getAttribute('data-stage-index'));
        void state.controller.dispatch('patchDraft', (draft) => ({
          ...draft,
          stages: patchDraftArrayItem(draft.stages, index, { [field]: target.value }),
        }));
      }
    }
  });

  state.elements.form.addEventListener('click', (event) => {
    const actionTarget = event.target instanceof Element ? event.target.closest('[data-action]') : null;
    const action = actionTarget?.getAttribute('data-action');
    if (!action)
    {
      return;
    }

    if (action === 'add-parameter')
    {
      void state.controller.dispatch('patchDraft', (draft) => ({
        ...draft,
        abstractParameters: [...draft.abstractParameters, createAbstractParameterDraft()],
      }));
      return;
    }

    if (action === 'add-stage')
    {
      void state.controller.dispatch('patchDraft', (draft) => ({
        ...draft,
        stages: [...draft.stages, createStageDraft()],
      }));
      return;
    }

    if (action === 'reset')
    {
      void state.controller.dispatch('resetDraft');
      return;
    }

    if (action === 'duplicate')
    {
      const selectedEntry = getSelectedEntry(state);
      if (!selectedEntry)
      {
        return;
      }

      void state.controller.dispatch('startCreate', {
        seed: createDuplicateSceneDraft(selectedEntry, getViewModel(state).savedScenes),
      });
      return;
    }

    if (action === 'remove')
    {
      void state.controller.dispatch('deleteSelection');
      return;
    }

    const parameterCard = actionTarget.closest('[data-parameter-index]');
    if (parameterCard && action === 'remove-parameter')
    {
      const index = Number(parameterCard.getAttribute('data-parameter-index'));
      void state.controller.dispatch('patchDraft', (draft) => ({
        ...draft,
        abstractParameters: draft.abstractParameters.filter((_, candidateIndex) => candidateIndex !== index),
      }));
      return;
    }

    const stageCard = actionTarget.closest('[data-stage-index]');
    if (stageCard)
    {
      const index = Number(stageCard.getAttribute('data-stage-index'));
      if (action === 'remove-stage')
      {
        void state.controller.dispatch('patchDraft', (draft) => {
          const nextStages = draft.stages.filter((_, candidateIndex) => candidateIndex !== index);
          return {
            ...draft,
            stages: nextStages.length > 0 ? nextStages : [createStageDraft()],
          };
        });
        return;
      }

      if (action === 'move-stage-up')
      {
        void state.controller.dispatch('patchDraft', (draft) => ({
          ...draft,
          stages: moveDraftStage(draft.stages, index, index - 1),
        }));
        return;
      }

      if (action === 'move-stage-down')
      {
        void state.controller.dispatch('patchDraft', (draft) => ({
          ...draft,
          stages: moveDraftStage(draft.stages, index, index + 1),
        }));
      }
    }
  });

  state.elements.page.addEventListener('click', (event) => {
    const target = event.target instanceof Element ? event.target : null;
    if (!target)
    {
      return;
    }

    const actionTarget = target.closest('[data-action]');
    const card = target.closest('[data-entry-id]');
    const entryId = card?.getAttribute('data-entry-id') || '';

    if (actionTarget?.getAttribute('data-action') === 'inspect' && entryId)
    {
      void state.controller.dispatch('selectEntry', { selectionKey: entryId });
      return;
    }

    if (entryId && !actionTarget)
    {
      void state.controller.dispatch('selectEntry', { selectionKey: entryId });
    }
  });
}

async function initializeScenePage(documentRef = document)
{
  const root = getPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  root.setAttribute('aria-busy', 'true');

  const elements = getPageElements(root);
  validatePageElements(elements);

  const controller = createSceneManagementController(await createApi());
  const state = {
    root,
    documentRef,
    windowRef: documentRef.defaultView ?? window,
    elements,
    controller,
  };

  controller.store.addStartListener(() => render(state));
  controller.store.addListener(() => render(state));

  bindEvents(state);
  render(state);
  await controller.dispatch('hydrateFromCache');
  await controller.dispatch('loadSnapshot');
  render(state);
  root.removeAttribute('aria-busy');
}

initializeScenePage();
