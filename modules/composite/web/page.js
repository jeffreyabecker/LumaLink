import '@shell/styles.css';
import { createApi } from '@shell/api/http-api.js';
import {
  createDefaultAbstractValues,
  resolveCompositeSpec,
  serializeResolvedStagesForPayload,
  synchronizeAbstractValues,
} from '@modules/web_frontend/composite-parser/resolver.js';
import { resolveLookupChoices } from '@modules/web_frontend/composite-parser/builtins.js';
import { deleteCompositeSpec, loadCompositeSpecEntries, saveCompositeSpec } from '@modules/composite/store.js';
import { createBlankCompositeSpec } from '@modules/composite/template.js';
import {
  compositeSpecUsesDeviceConstant,
  createEffectCatalogIndex,
  normalizeTagList,
  validateCompositeSpec,
} from '@modules/web_frontend/composite-parser/validation.js';

const DefaultSegmentKey = 'main';
const DefaultMillisecondsPerTick = 33;
const CompositePageId = 'tools.composite';

function getMetaContent(name, documentRef = document)
{
  const meta = documentRef.querySelector(`meta[name="${name}"]`);
  return meta?.getAttribute('content') ?? '';
}

function readPageContext(documentRef = document)
{
  return {
    currentPage: getMetaContent('picoled:current-page', documentRef),
  };
}

function findPageRoot(documentRef = document)
{
  return documentRef.querySelector('[data-shell-slot="page"]');
}

function prettyJson(value)
{
  return JSON.stringify(value, null, 2);
}

function normalizeParameter(parameter)
{
  return {
    id: parameter?.id || '',
    displayName: parameter?.displayName || parameter?.id || 'Parameter',
    icon: parameter?.icon || '',
    valueType: parameter?.valueType || 'integer',
    controlType: parameter?.controlType || 'auto',
    initialValue: parameter?.initialValue,
    minValue: parameter?.minValue,
    maxValue: parameter?.maxValue,
    unit: parameter?.unit || '',
    options: Array.isArray(parameter?.options) ? parameter.options : [],
  };
}

function normalizeEffect(effect)
{
  const tags = normalizeTagList(effect?.tags);
  return {
    id: effect?.id || '',
    displayName: effect?.displayName || effect?.id || 'Unnamed Effect',
    sourceModule: effect?.sourceModule || 'unknown',
    description: effect?.description || '',
    tags,
    stageKind: tags.includes('overlay') ? 'filter' : 'source',
    parameters: Array.isArray(effect?.parameters) ? effect.parameters.map(normalizeParameter) : [],
  };
}

function formatTags(tags)
{
  const normalized = normalizeTagList(tags);
  return normalized.length > 0 ? normalized.join(', ') : 'none';
}

function formatRange(parameter)
{
  if (parameter.minValue === undefined && parameter.maxValue === undefined)
  {
    return 'unbounded';
  }

  return `${parameter.minValue ?? '-inf'} .. ${parameter.maxValue ?? '+inf'}${parameter.unit ? ` ${parameter.unit}` : ''}`;
}

function createElement(tagName, className, textContent)
{
  const element = document.createElement(tagName);
  if (className)
  {
    element.className = className;
  }

  if (textContent !== undefined)
  {
    element.textContent = textContent;
  }

  return element;
}

function createButton(label, variant, onClick, disabled = false)
{
  const button = createElement('button', `action-button ${variant ? `is-${variant}` : ''}`, label);
  button.type = 'button';
  button.disabled = disabled;
  button.addEventListener('click', onClick);
  return button;
}

function createChip(label, tone = 'default')
{
  return createElement('span', `chip is-${tone}`, label);
}

function getSelectedEntry(state)
{
  return state.entries.find((entry) => entry.entryId === state.selectedEntryId) ?? null;
}

function refreshResolution(state)
{
  state.resolvedStages = null;
  state.resolutionError = '';

  if (!state.parsedSpec || !state.validation.valid)
  {
    return;
  }

  try
  {
    state.resolvedStages = resolveCompositeSpec(state.parsedSpec, state.abstractValues, {
      effectsById: state.effectsById,
      msPerTick: state.millisecondsPerTick,
    });
  }
  catch (error)
  {
    state.resolutionError = error instanceof Error ? error.message : 'Unable to resolve the composite spec.';
  }
}

function refreshEditorState(state)
{
  state.editorParseError = '';
  state.parsedSpec = null;
  state.validation = { valid: false, issues: [] };
  state.usesMillisecondsPerTick = false;

  try
  {
    state.parsedSpec = JSON.parse(state.editorText);
    state.validation = validateCompositeSpec(state.parsedSpec, { effectsById: state.effectsById });
    state.abstractValues = synchronizeAbstractValues(state.abstractValues, state.parsedSpec);
    state.usesMillisecondsPerTick = compositeSpecUsesDeviceConstant(state.parsedSpec, 'ms_per_tick');
  }
  catch (error)
  {
    state.editorParseError = error instanceof Error ? error.message : 'Invalid JSON.';
  }

  refreshResolution(state);
}

function loadSpecIntoEditor(state, spec, selectedEntryId = null)
{
  state.selectedEntryId = selectedEntryId;
  state.editorText = prettyJson(spec);
  state.abstractValues = createDefaultAbstractValues(spec);
  refreshEditorState(state);
}

async function reloadEntries(state, preferredSpecId = null)
{
  const loaded = await loadCompositeSpecEntries(state.api);
  state.entries = loaded.entries;
  state.entryIssues = loaded.issues;

  if (!preferredSpecId)
  {
    return;
  }

  const preferredEntry = state.entries.find((entry) => entry.spec.id === preferredSpecId) ?? null;
  if (preferredEntry)
  {
    loadSpecIntoEditor(state, preferredEntry.spec, preferredEntry.entryId);
  }
}

async function runStateAction(state, label, operation)
{
  state.busyLabel = label;
  state.notice = '';
  state.actionError = '';
  renderLoadedState(state.root, state);

  try
  {
    await operation();
    state.notice = `${label} complete.`;
  }
  catch (error)
  {
    state.actionError = error instanceof Error ? error.message : `${label} failed.`;
  }
  finally
  {
    state.busyLabel = '';
    renderLoadedState(state.root, state);
  }
}

function createInitialState(root, api, effects, entries, entryIssues)
{
  const initialSpec = entries[0]?.spec ?? createBlankCompositeSpec();
  const state = {
    root,
    api,
    effects,
    effectsById: createEffectCatalogIndex(effects),
    entries,
    entryIssues,
    selectedEntryId: entries[0]?.entryId ?? null,
    editorText: prettyJson(initialSpec),
    editorParseError: '',
    parsedSpec: null,
    validation: { valid: false, issues: [] },
    abstractValues: createDefaultAbstractValues(initialSpec),
    resolvedStages: null,
    resolutionError: '',
    busyLabel: '',
    notice: '',
    actionError: '',
    segmentKey: DefaultSegmentKey,
    millisecondsPerTick: DefaultMillisecondsPerTick,
    timingNote: 'The current control surface does not expose render tick duration. The client starts from the firmware default of 33 ms and lets you override it for specs that reference ms_per_tick.',
    usesMillisecondsPerTick: false,
    lastAppliedPayload: null,
    lastAppliedSnapshot: null,
  };

  refreshEditorState(state);
  return state;
}

function createHero(state)
{
  const hero = createElement('section', 'hero');

  const lead = createElement('div');
  lead.append(
    createElement('p', 'eyebrow', 'Composite Effect Studio'),
    createElement('h1', null, 'Author, validate, resolve, persist, and apply multi-stage composites on the client.'),
    createElement(
      'p',
      'hero-copy',
      'This page keeps composite specs entirely in the web client, validates them against the live effect catalog, stores them through the preset value seam, and applies only the fully resolved effectStages payload to the device.'
    )
  );

  const stats = createElement('div', 'hero-stats');
  const sourceCount = state.effects.filter((effect) => effect.stageKind === 'source').length;
  const filterCount = state.effects.length - sourceCount;

  const statItems = [
    { label: 'Live effects', value: String(state.effects.length), tone: 'default' },
    { label: 'Source stages', value: String(sourceCount), tone: 'accent' },
    { label: 'Filter stages', value: String(filterCount), tone: 'warm' },
    { label: 'Stored specs', value: String(state.entries.length), tone: 'default' },
  ];

  for (const item of statItems)
  {
    const card = createElement('article', 'stat-card');
    card.append(
      createElement('span', 'stat-label', item.label),
      createElement('strong', `stat-value is-${item.tone}`, item.value)
    );
    stats.appendChild(card);
  }

  if (state.busyLabel || state.notice || state.actionError)
  {
    const banner = createElement('div', `status-banner ${state.actionError ? 'is-error' : state.busyLabel ? 'is-busy' : 'is-success'}`);
    banner.textContent = state.actionError || state.busyLabel || state.notice;
    stats.appendChild(banner);
  }

  hero.append(lead, stats);
  return hero;
}

function createBrowserPanel(state)
{
  const panel = createElement('section', 'panel');

  const header = createElement('div', 'panel-header panel-header-split');
  const heading = createElement('div');
  heading.append(
    createElement('p', 'stack-label', 'Phase G Browser'),
    createElement('h2', 'section-title', 'Composite specs')
  );

  const actions = createElement('div', 'button-row');
  actions.append(
    createButton('New Blank', 'secondary', () =>
    {
      state.selectedEntryId = null;
      state.actionError = '';
      state.notice = '';
      state.abstractValues = Object.create(null);
      loadSpecIntoEditor(state, createBlankCompositeSpec(), null);
      renderLoadedState(state.root, state);
    }, Boolean(state.busyLabel)),
    createButton('Refresh Device', 'ghost', async () =>
    {
      await runStateAction(state, 'Reloading composite specs', async () =>
      {
        await reloadEntries(state, state.parsedSpec?.id ?? null);
      });
    }, Boolean(state.busyLabel))
  );

  header.append(heading, actions);
  panel.appendChild(header);

  const summary = createElement('div', 'inline-meta');
  summary.append(
    createChip(`${state.entries.filter((entry) => entry.source === 'device').length} device`, 'accent'),
    createChip(`${state.entries.filter((entry) => entry.source === 'bundle').length} bundled`, 'warm')
  );
  panel.appendChild(summary);

  if (state.entryIssues.length > 0)
  {
    const issueBox = createElement('div', 'notice-card is-warning');
    issueBox.append(createElement('strong', null, 'Preset store issues'));
    const list = createElement('ul', 'issue-list');
    for (const issue of state.entryIssues)
    {
      const item = createElement('li', 'issue-item', issue);
      list.appendChild(item);
    }
    issueBox.appendChild(list);
    panel.appendChild(issueBox);
  }

  const list = createElement('div', 'spec-list');
  if (state.entries.length === 0)
  {
    list.appendChild(createElement('p', 'empty-inline', 'No composite specs are stored on the device yet. Start with a blank draft and save it through the preset seam.'));
  }
  else
  {
    for (const entry of state.entries)
    {
      const button = createElement('button', `spec-list-item ${entry.entryId === state.selectedEntryId ? 'is-selected' : ''}`);
      button.type = 'button';
      button.disabled = Boolean(state.busyLabel);
      button.addEventListener('click', () =>
      {
        loadSpecIntoEditor(state, entry.spec, entry.entryId);
        renderLoadedState(state.root, state);
      });

      const titleRow = createElement('div', 'spec-list-row');
      titleRow.append(
        createElement('strong', 'spec-list-title', entry.spec.displayName || entry.spec.id),
        createChip(entry.source === 'device' ? 'Device' : 'Bundled', entry.source === 'device' ? 'accent' : 'warm')
      );

      const meta = createElement('p', 'spec-list-meta', entry.spec.id);
      const tags = createElement('p', 'spec-list-tags', formatTags(entry.spec.tags));

      button.append(titleRow, meta, tags);
      list.appendChild(button);
    }
  }

  panel.appendChild(list);
  return panel;
}

function createValidationPanel(state)
{
  const panel = createElement('section', 'panel');
  const header = createElement('div', 'panel-header panel-header-split');
  header.append(
    (() =>
    {
      const block = createElement('div');
      block.append(
        createElement('p', 'stack-label', 'CE-01 Validation'),
        createElement('h2', 'section-title', 'Spec health')
      );
      return block;
    })(),
    state.parsedSpec && state.validation.valid && !state.editorParseError
      ? createChip('Valid', 'success')
      : createChip('Needs attention', 'warm')
  );
  panel.appendChild(header);

  if (state.editorParseError)
  {
    const parseError = createElement('div', 'notice-card is-error');
    parseError.append(
      createElement('strong', null, 'JSON parse error'),
      createElement('p', 'notice-copy', state.editorParseError)
    );
    panel.appendChild(parseError);
    return panel;
  }

  if (!state.parsedSpec)
  {
    panel.appendChild(createElement('p', 'empty-inline', 'Paste or author a composite spec JSON document to validate it against the live effect catalog.'));
    return panel;
  }

  if (state.validation.valid)
  {
    const success = createElement('div', 'notice-card is-success');
    success.append(
      createElement('strong', null, 'Composite spec is valid'),
      createElement(
        'p',
        'notice-copy',
        `Validated against ${state.effects.length} live effect registrations. Stage ordering, expression references, lookup refs, and stage-kind assignments all check out.`
      )
    );
    panel.appendChild(success);
  }
  else
  {
    const issueList = createElement('ul', 'issue-list');
    for (const issue of state.validation.issues)
    {
      const item = createElement('li', 'issue-item');
      const path = createElement('strong', 'issue-path', issue.path);
      const message = createElement('span', 'issue-message', issue.message);
      item.append(path, message);
      issueList.appendChild(item);
    }

    panel.appendChild(issueList);
  }

  return panel;
}

function createEditorPanel(state)
{
  const panel = createElement('section', 'panel editor-panel');
  const header = createElement('div', 'panel-header panel-header-split');

  const heading = createElement('div');
  heading.append(
    createElement('p', 'stack-label', 'CE-04 and CE-07'),
    createElement('h2', 'section-title', 'Authoring and preset persistence')
  );

  const actions = createElement('div', 'button-row');
  actions.append(
    createButton('Save to Device', 'accent', async () =>
    {
      await runStateAction(state, 'Saving composite spec', async () =>
      {
        if (!state.parsedSpec || !state.validation.valid)
        {
          throw new Error('Only valid composite specs can be saved.');
        }

        await saveCompositeSpec(state.api, state.parsedSpec);
        await reloadEntries(state, state.parsedSpec.id);
      });
    }, Boolean(state.busyLabel) || !state.parsedSpec || !state.validation.valid),
    createButton('Delete Device Copy', 'danger', async () =>
    {
      await runStateAction(state, 'Deleting composite spec', async () =>
      {
        const selectedEntry = getSelectedEntry(state);
        if (!selectedEntry || selectedEntry.source !== 'device')
        {
          throw new Error('Select a stored device spec to delete it.');
        }

        await deleteCompositeSpec(state.api, selectedEntry.spec.id);
        await reloadEntries(state);

        const nextEntry = state.entries[0] ?? null;
        loadSpecIntoEditor(state, nextEntry?.spec ?? createBlankCompositeSpec(), nextEntry?.entryId ?? null);
      });
    }, Boolean(state.busyLabel) || getSelectedEntry(state)?.source !== 'device')
  );

  header.append(heading, actions);
  panel.appendChild(header);

  const help = createElement('p', 'panel-copy', 'Use live effect ids and parameter ids from the reference panel below. The editor saves the JSON document opaquely through presets.value.set under composite_effects/<id>.');
  panel.appendChild(help);

  const editor = createElement('textarea', 'editor-textarea');
  editor.spellcheck = false;
  editor.value = state.editorText;
  editor.addEventListener('input', () =>
  {
    state.editorText = editor.value;
    refreshEditorState(state);
    renderLoadedState(state.root, state);
  });

  panel.appendChild(editor);
  return panel;
}

function createAbstractSelectChoices(parameter)
{
  if (parameter.type === 'Lookup')
  {
    return (resolveLookupChoices(parameter) ?? []).map((choice, index) => ({
      value: index,
      displayName: choice.displayName,
    }));
  }

  if (parameter.type === 'Select' && Array.isArray(parameter.choices) && parameter.choices.length > 0)
  {
    return parameter.choices.map((choice) => ({
      value: Number(choice.value),
      displayName: choice.displayName,
    }));
  }

  if (parameter.type === 'Select'
      && Number.isInteger(parameter.minValue)
      && Number.isInteger(parameter.maxValue)
      && (parameter.maxValue - parameter.minValue) <= 12)
  {
    const choices = [];
    for (let value = parameter.minValue; value <= parameter.maxValue; value += 1)
    {
      choices.push({ value, displayName: String(value) });
    }
    return choices;
  }

  return [];
}

function createAbstractControl(parameter, state)
{
  const card = createElement('section', 'parameter-card');
  const header = createElement('div', 'parameter-header');
  header.append(
    createElement('h3', 'parameter-title', parameter.displayName),
    createElement('div', 'parameter-meta', `${parameter.id} • ${parameter.type}${parameter.unit ? ` • ${parameter.unit}` : ''}`)
  );
  card.appendChild(header);

  const currentValue = state.abstractValues[parameter.id];
  let control = null;

  if (parameter.type === 'Slider')
  {
    const wrap = createElement('div', 'slider-wrap');
    const input = createElement('input');
    input.type = 'range';
    input.min = String(parameter.minValue);
    input.max = String(parameter.maxValue);
    input.step = '0.01';
    input.value = String(currentValue);

    const readout = createElement('output', 'slider-readout', `${currentValue}${parameter.unit ? ` ${parameter.unit}` : ''}`);
    input.addEventListener('input', () =>
    {
      state.abstractValues[parameter.id] = Number.parseFloat(input.value);
      refreshResolution(state);
      renderLoadedState(state.root, state);
    });

    wrap.append(input, readout);
    control = wrap;
  }
  else if (parameter.type === 'Toggle')
  {
    const wrap = createElement('label', 'toggle-field');
    const input = createElement('input');
    input.type = 'checkbox';
    input.checked = Boolean(currentValue);
    input.addEventListener('change', () =>
    {
      state.abstractValues[parameter.id] = input.checked;
      refreshResolution(state);
      renderLoadedState(state.root, state);
    });
    wrap.append(input, createElement('span', null, input.checked ? 'Enabled' : 'Disabled'));
    control = wrap;
  }
  else if (parameter.type === 'Select' || parameter.type === 'Lookup')
  {
    const select = createElement('select', 'textish-input');
    const choices = createAbstractSelectChoices(parameter);
    for (const choice of choices)
    {
      const option = createElement('option');
      option.value = String(choice.value);
      option.textContent = choice.displayName;
      select.appendChild(option);
    }

    select.value = String(currentValue);
    select.addEventListener('change', () =>
    {
      state.abstractValues[parameter.id] = parameter.type === 'Lookup'
        ? Number.parseInt(select.value, 10)
        : Number.parseFloat(select.value);
      refreshResolution(state);
      renderLoadedState(state.root, state);
    });
    control = select;
  }
  else
  {
    const input = createElement('input', 'textish-input');
    input.type = 'number';
    input.value = String(currentValue);
    input.addEventListener('input', () =>
    {
      state.abstractValues[parameter.id] = Number.parseFloat(input.value);
      refreshResolution(state);
      renderLoadedState(state.root, state);
    });
    control = input;
  }

  card.appendChild(control);
  return card;
}

function createApplyPanel(state)
{
  const panel = createElement('section', 'panel');
  const header = createElement('div', 'panel-header panel-header-split');

  const heading = createElement('div');
  heading.append(
    createElement('p', 'stack-label', 'CE-05 and CE-06'),
    createElement('h2', 'section-title', 'Resolve and apply')
  );

  const applyButton = createButton('Apply to Segment', 'accent', async () =>
  {
    await runStateAction(state, 'Applying composite effect', async () =>
    {
      if (!state.parsedSpec || !state.validation.valid || !Array.isArray(state.resolvedStages))
      {
        throw new Error('Resolve a valid composite spec before applying it.');
      }

      const segmentKey = state.segmentKey.trim() || DefaultSegmentKey;
      const payload = {
        segmentKey,
        effectStages: serializeResolvedStagesForPayload(state.resolvedStages),
      };

      await state.api.rendering.segmentState.upsert({ segmentKey });
      await state.api.rendering.segmentState.renderMode.set({ segmentKey, renderMode: 'effect' });
      await state.api.rendering.segmentState.effectStages.set(payload);
      state.lastAppliedPayload = payload;

      try
      {
        state.lastAppliedSnapshot = await state.api.rendering.segmentState.get({ segmentKey });
      }
      catch
      {
        state.lastAppliedSnapshot = null;
      }
    });
  }, Boolean(state.busyLabel) || !state.parsedSpec || !state.validation.valid || !Array.isArray(state.resolvedStages));

  header.append(heading, applyButton);
  panel.appendChild(header);

  const controls = createElement('div', 'control-strip');
  const segmentField = createElement('label', 'field-block');
  segmentField.append(
    createElement('span', 'field-label', 'Segment key'),
    (() =>
    {
      const input = createElement('input', 'textish-input');
      input.type = 'text';
      input.value = state.segmentKey;
      input.addEventListener('input', () =>
      {
        state.segmentKey = input.value;
      });
      return input;
    })()
  );

  const timingField = createElement('label', 'field-block');
  timingField.append(
    createElement('span', 'field-label', 'ms_per_tick context'),
    (() =>
    {
      const input = createElement('input', 'textish-input');
      input.type = 'number';
      input.min = '1';
      input.step = '1';
      input.value = String(state.millisecondsPerTick);
      input.addEventListener('input', () =>
      {
        state.millisecondsPerTick = Math.max(1, Number.parseInt(input.value || String(DefaultMillisecondsPerTick), 10));
        refreshResolution(state);
        renderLoadedState(state.root, state);
      });
      return input;
    })()
  );

  controls.append(segmentField, timingField);
  panel.appendChild(controls);

  const timingNote = createElement('p', 'panel-copy', state.timingNote);
  panel.appendChild(timingNote);

  if (state.usesMillisecondsPerTick)
  {
    panel.appendChild(createElement('p', 'notice-inline', 'This spec references ms_per_tick, so the timing context above will affect the resolved payload.'));
  }

  const parameterGrid = createElement('div', 'parameter-grid');
  if (state.parsedSpec && Array.isArray(state.parsedSpec.abstractParameters) && state.parsedSpec.abstractParameters.length > 0)
  {
    for (const parameter of state.parsedSpec.abstractParameters)
    {
      parameterGrid.appendChild(createAbstractControl(parameter, state));
    }
  }
  else
  {
    parameterGrid.appendChild(createElement('p', 'empty-inline', 'This composite spec has no abstract controls. The resolved stage list can still be applied directly once the JSON is valid.'));
  }
  panel.appendChild(parameterGrid);

  if (state.resolutionError)
  {
    const resolutionNotice = createElement('div', 'notice-card is-error');
    resolutionNotice.append(
      createElement('strong', null, 'Resolution error'),
      createElement('p', 'notice-copy', state.resolutionError)
    );
    panel.appendChild(resolutionNotice);
    return panel;
  }

  if (Array.isArray(state.resolvedStages))
  {
    const stageList = createElement('div', 'resolved-stage-list');
    for (const stage of state.resolvedStages)
    {
      const card = createElement('article', 'resolved-stage-card');
      const title = createElement('div', 'resolved-stage-header');
      title.append(
        createElement('strong', null, `${stage.stageIndex}. ${stage.effectId}`),
        createChip(stage.stageIndex === 0 ? 'Source' : 'Filter', stage.stageIndex === 0 ? 'accent' : 'warm')
      );

      const code = createElement('pre', 'mini-code');
      code.textContent = prettyJson(stage.parameters);

      card.append(title, code);
      stageList.appendChild(card);
    }

    const payloadTitle = createElement('div', 'panel-header panel-header-split');
    payloadTitle.append(
      (() =>
      {
        const block = createElement('div');
        block.append(
          createElement('p', 'stack-label', 'Resolved output'),
          createElement('h3', 'subsection-title', 'Effect stages payload')
        );
        return block;
      })(),
      createChip(`${state.resolvedStages.length} stages`, 'success')
    );

    const payloadPreview = createElement('pre', 'code-preview');
    payloadPreview.textContent = prettyJson({
      segmentKey: state.segmentKey.trim() || DefaultSegmentKey,
      effectStages: serializeResolvedStagesForPayload(state.resolvedStages),
    });

    panel.append(stageList, payloadTitle, payloadPreview);
  }

  if (state.lastAppliedPayload)
  {
    const applied = createElement('div', 'notice-card is-success');
    applied.append(
      createElement('strong', null, 'Last apply'),
      createElement('p', 'notice-copy', `Pushed ${state.lastAppliedPayload.effectStages.length} stage(s) to segment '${state.lastAppliedPayload.segmentKey}'.`)
    );

    if (state.lastAppliedSnapshot?.stateVersion !== undefined)
    {
      applied.appendChild(createElement('p', 'notice-copy', `Latest rendering stateVersion: ${state.lastAppliedSnapshot.stateVersion}`));
    }

    panel.appendChild(applied);
  }

  return panel;
}

function createEffectReferencePanel(state)
{
  const panel = createElement('section', 'panel');
  const header = createElement('div', 'panel-header panel-header-split');
  header.append(
    (() =>
    {
      const block = createElement('div');
      block.append(
        createElement('p', 'stack-label', 'Live catalog reference'),
        createElement('h2', 'section-title', 'Effect ids and parameter domains')
      );
      return block;
    })(),
    createChip(`${state.effects.length} registrations`, 'accent')
  );
  panel.appendChild(header);

  const list = createElement('div', 'effect-reference-grid');
  for (const effect of state.effects)
  {
    const card = createElement('article', 'effect-reference-card');
    const titleRow = createElement('div', 'effect-reference-header');
    titleRow.append(
      createElement('strong', null, effect.displayName),
      createChip(effect.stageKind === 'source' ? 'Source' : 'Filter', effect.stageKind === 'source' ? 'accent' : 'warm')
    );

    const identifier = createElement('p', 'effect-reference-id', effect.id);
    const description = createElement('p', 'effect-reference-description', effect.description || 'No description available.');
    const tags = createElement('p', 'effect-reference-tags', `Tags: ${formatTags(effect.tags)}`);

    const params = createElement('div', 'parameter-reference-list');
    for (const parameter of effect.parameters)
    {
      const item = createElement('div', 'parameter-reference-item');
      item.append(
        createElement('strong', null, parameter.id),
        createElement('span', null, `${parameter.displayName} • ${parameter.valueType} • ${formatRange(parameter)}`)
      );
      params.appendChild(item);
    }

    card.append(titleRow, identifier, description, tags, params);
    list.appendChild(card);
  }

  panel.appendChild(list);
  return panel;
}

function renderLoadedState(root, state)
{
  root.innerHTML = '';

  const page = createElement('div', 'app-shell');
  const layout = createElement('div', 'studio-layout');
  const leftColumn = createElement('div', 'column-stack');
  const rightColumn = createElement('div', 'column-stack');

  leftColumn.append(
    createBrowserPanel(state),
    createValidationPanel(state)
  );

  rightColumn.append(
    createEditorPanel(state),
    createApplyPanel(state)
  );

  layout.append(leftColumn, rightColumn);
  page.append(
    createHero(state),
    layout,
    createEffectReferencePanel(state)
  );

  root.appendChild(page);
}

function renderLoading(root)
{
  root.innerHTML = '<section class="empty-state"><h1>Loading composite effect studio</h1><p>Fetching the checked-in API manifest, effect registrations, and stored composite specs.</p></section>';
}

function renderError(root, error)
{
  root.innerHTML = `
    <section class="empty-state">
      <h1>Composite studio unavailable</h1>
      <p>${error?.message || 'The web UI could not initialize the composite effect client.'}</p>
    </section>
  `;
}

export async function renderCompositeStudioPage(root)
{
  renderLoading(root);

  try
  {
    const api = await createApi();
    const payload = await api.effects.catalog.get();
    const effects = Array.isArray(payload?.effects) ? payload.effects.map(normalizeEffect) : [];
    const loadedEntries = await loadCompositeSpecEntries(api);
    const state = createInitialState(root, api, effects, loadedEntries.entries, loadedEntries.issues);
    renderLoadedState(root, state);
  }
  catch (error)
  {
    renderError(root, error);
  }
}

export async function bootstrapCompositeStudioPage(documentRef = document)
{
  const pageContext = readPageContext(documentRef);
  if (pageContext.currentPage !== CompositePageId)
  {
    return;
  }

  const root = findPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  await renderCompositeStudioPage(root);
}

if (typeof document !== 'undefined')
{
  void bootstrapCompositeStudioPage();
}
