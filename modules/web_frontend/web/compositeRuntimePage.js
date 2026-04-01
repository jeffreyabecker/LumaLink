import '../../../web/src/styles.css';
import './coreAppPage.css';

import { resolveLookupChoices } from '../../composite/web/builtins.js';
import { createApi } from '../../../web/src/api/catalog.js';
import { readShellContext } from '../../../web/src/shellRuntime.js';

import {
  DefaultCompositeMillisecondsPerTick,
  DefaultCompositeSegmentKey,
  applyCompositeRuntimeSelection,
  createCompositeRuntimePayload,
  loadCompositeRuntimeCatalog,
  prepareCompositeRuntimeState,
} from './compositeRuntimeClient.js';

const PageConfigurations = {
  'home.overview': {
    eyebrow: 'Home overview',
    title: 'Start from a saved composite',
    description: 'Home stays a launcher. It surfaces a short list of saved composite looks you can inspect and play without opening the advanced editor.',
    entryLimit: 3,
    summaryLabel: 'Launcher slice',
    footerLinks: [
      { href: '/effects/', label: 'Browse Effects', variant: 'ghost' },
      { href: '/library/', label: 'Open Library', variant: 'ghost' },
      { href: '/tools/composite/', label: 'Composite Studio', variant: 'accent' },
    ],
  },
  'effects.overview': {
    eyebrow: 'Effects curation',
    title: 'Browse runtime composite effects',
    description: 'Saved composite entries now participate in the main Effects surface as first-class playable items, while the advanced JSON authoring flow remains in Tools.',
    entryLimit: null,
    summaryLabel: 'Composite runtime catalog',
    footerLinks: [
      { href: '/', label: 'Back to Home', variant: 'ghost' },
      { href: '/library/', label: 'Saved Library', variant: 'ghost' },
      { href: '/tools/composite/', label: 'Open Studio', variant: 'accent' },
    ],
  },
  'library.overview': {
    eyebrow: 'Reusable saved items',
    title: 'Saved composite library',
    description: 'Library can browse bundled and device-stored composite entries and launch them directly, without routing everyday playback through the editor.',
    entryLimit: null,
    summaryLabel: 'Saved entries',
    footerLinks: [
      { href: '/', label: 'Back to Home', variant: 'ghost' },
      { href: '/effects/', label: 'Go to Effects', variant: 'ghost' },
      { href: '/tools/composite/', label: 'Composite Studio', variant: 'accent' },
    ],
  },
};

function createElement(tagName, className = '', textContent = undefined)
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

function createPill(label, value, tone = 'accent')
{
  const pill = createElement('div', 'core-page__pill');
  pill.setAttribute('data-tone', tone);
  pill.append(
    createElement('span', 'core-page__pill-label', label),
    createElement('strong', 'core-page__pill-value', value)
  );
  return pill;
}

function createLink(link)
{
  const anchor = createElement('a', 'core-page__link', link.label);
  anchor.href = link.href;
  anchor.setAttribute('data-variant', link.variant || 'ghost');
  return anchor;
}

function createButton(label, variant, onClick, disabled = false)
{
  const button = createElement('button', 'core-page__button', label);
  button.type = 'button';
  button.disabled = disabled;
  button.setAttribute('data-variant', variant);
  button.addEventListener('click', onClick);
  return button;
}

function prettyJson(value)
{
  return JSON.stringify(value, null, 2);
}

function describeEntry(entry)
{
  const spec = entry?.spec ?? {};
  return {
    title: spec.displayName || spec.id || 'Unnamed composite',
    description: spec.description || 'No description available.',
    tags: Array.isArray(spec.tags) ? spec.tags : [],
    abstractParameterCount: Array.isArray(spec.abstractParameters) ? spec.abstractParameters.length : 0,
    stageCount: Array.isArray(spec.stages) ? spec.stages.length : 0,
    sourceTone: entry?.source === 'device' ? 'success' : 'accent',
    sourceLabel: entry?.source === 'device' ? 'Stored on device' : 'Bundled',
  };
}

function getSelectedEntry(state)
{
  return state.entries.find((entry) => entry.entryId === state.selectedEntryId) ?? null;
}

function refreshSelectedEntry(state)
{
  const selected = getSelectedEntry(state);
  state.notice = '';
  state.actionError = '';

  if (!selected)
  {
    state.abstractValues = {};
    state.validation = { valid: false, issues: [] };
    state.usesMillisecondsPerTick = false;
    state.resolvedStages = null;
    state.resolutionError = '';
    return;
  }

  const prepared = prepareCompositeRuntimeState(selected.spec, state.effectsById, {
    abstractValues: state.abstractValues,
    msPerTick: state.millisecondsPerTick,
  });
  state.abstractValues = prepared.abstractValues;
  state.validation = prepared.validation;
  state.usesMillisecondsPerTick = prepared.usesMillisecondsPerTick;
  state.resolvedStages = prepared.resolvedStages;
  state.resolutionError = prepared.resolutionError;
}

function selectEntry(state, entryId)
{
  state.selectedEntryId = entryId;
  state.abstractValues = {};
  state.lastAppliedPayload = null;
  state.lastAppliedSnapshot = null;
  refreshSelectedEntry(state);
  renderRuntimePage(state);
}

async function runAction(state, label, operation)
{
  state.busyLabel = label;
  state.notice = '';
  state.actionError = '';
  renderRuntimePage(state);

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
    renderRuntimePage(state);
  }
}

function createHero(state)
{
  const hero = createElement('section', 'core-page__hero');
  hero.append(
    createElement('p', 'core-page__eyebrow', state.page.eyebrow),
    createElement('h1', 'core-page__title', state.page.title),
    createElement('p', 'core-page__body', state.page.description)
  );

  const summary = createElement('div', 'core-page__summary-grid');
  summary.append(
    createCard('Saved composites', String(state.visibleEntries.length), 'The core app now owns the runtime-facing browse and launch path.'),
    createCard('Live effect ids', String(state.effects.length), 'Resolved composite payloads still bind against the live effect catalog.'),
    createCard('Editor ownership', 'Tools', 'Raw composite authoring remains isolated behind the advanced Composite Studio page.')
  );
  hero.appendChild(summary);

  const actions = createElement('div', 'core-page__hero-actions');
  for (const link of state.page.footerLinks)
  {
    actions.appendChild(createLink(link));
  }
  hero.appendChild(actions);
  return hero;
}

function createCard(label, value, copy)
{
  const card = createElement('article', 'core-page__card');
  card.append(
    createElement('p', 'core-page__meta', label),
    createElement('h2', 'core-page__section-title', value),
    createElement('p', 'core-page__pill-copy', copy)
  );
  return card;
}

function createIssuesNotice(state)
{
  if (state.entryIssues.length === 0)
  {
    return null;
  }

  const notice = createElement('section', 'core-page__notice');
  notice.setAttribute('data-tone', 'warning');
  notice.append(
    createElement('p', 'core-page__section-eyebrow', 'Stored entry issues'),
    createElement('h2', 'core-page__section-title', 'Some saved composite entries could not be loaded')
  );

  const list = createElement('ul', 'core-page__issue-list');
  for (const issue of state.entryIssues)
  {
    list.appendChild(createElement('li', '', issue));
  }
  notice.appendChild(list);
  return notice;
}

function createEntryList(state)
{
  const panel = createElement('section', 'core-page__panel');
  const header = createElement('div', 'core-page__panel-header');
  header.append(
    (() => {
      const block = createElement('div');
      block.append(
        createElement('p', 'core-page__section-eyebrow', state.page.summaryLabel),
        createElement('h2', 'core-page__section-title', 'Saved composite entries')
      );
      return block;
    })(),
    createPill('Visible', String(state.visibleEntries.length), 'accent')
  );
  panel.appendChild(header);

  if (state.visibleEntries.length === 0)
  {
    const empty = createElement('div', 'core-page__notice');
    empty.setAttribute('data-tone', 'warning');
    empty.append(
      createElement('h3', 'core-page__empty-title', 'No saved composites yet'),
      createElement('p', 'core-page__empty-copy', 'Create or store composite entries in Composite Studio, then launch them from the core app pages.')
    );
    panel.appendChild(empty);
    return panel;
  }

  const grid = createElement('div', 'core-page__entry-grid');
  for (const entry of state.visibleEntries)
  {
    const description = describeEntry(entry);
    const article = createElement('article', 'core-page__entry');
    article.setAttribute('data-selected', entry.entryId === state.selectedEntryId ? 'true' : 'false');

    const titleRow = createElement('div', 'core-page__entry-header');
    titleRow.append(
      (() => {
        const block = createElement('div');
        block.append(
          createElement('h3', 'core-page__entry-title', description.title),
          createElement('p', 'core-page__entry-copy', description.description)
        );
        return block;
      })(),
      createPill('Source', description.sourceLabel, description.sourceTone)
    );

    const tags = createElement('div', 'core-page__tag-row');
    tags.append(
      createPill('Stages', String(description.stageCount), 'warm'),
      createPill('Abstract controls', String(description.abstractParameterCount), 'accent')
    );

    const actions = createElement('div', 'core-page__entry-actions');
    actions.append(
      createButton('Inspect', 'ghost', () => selectEntry(state, entry.entryId), state.busyLabel.length > 0),
      createButton('Apply defaults', 'accent', async () => {
        selectEntry(state, entry.entryId);
        await runAction(state, 'Applying saved composite', async () => {
          const applied = await applyCompositeRuntimeSelection(state.api, {
            segmentKey: state.segmentKey,
            resolvedStages: state.resolvedStages,
          });
          state.lastAppliedPayload = applied.payload;
          state.lastAppliedSnapshot = applied.snapshot;
        });
      }, state.busyLabel.length > 0)
    );

    article.append(titleRow, tags, actions);
    grid.appendChild(article);
  }

  panel.appendChild(grid);
  return panel;
}

function createAbstractControl(parameter, state)
{
  const field = createElement('label', 'core-page__field');
  field.append(
    createElement('span', 'core-page__field-label', parameter.displayName || parameter.id),
    createElement('span', 'core-page__field-help', parameter.id)
  );

  const value = state.abstractValues[parameter.id];
  let control = null;

  switch (parameter.type)
  {
    case 'Toggle':
    {
      const input = createElement('input', 'core-page__toggle');
      input.type = 'checkbox';
      input.checked = Boolean(value);
      input.addEventListener('change', () => {
        state.abstractValues[parameter.id] = input.checked;
        refreshSelectedEntry(state);
        renderRuntimePage(state);
      });
      control = input;
      break;
    }

    case 'Select':
    {
      const select = createElement('select', 'core-page__select');
      for (const option of parameter.choices ?? [])
      {
        const element = createElement('option', '', option.label || String(option.value ?? 'Option'));
        element.value = String(option.value ?? 0);
        element.selected = Number(value) === Number(option.value ?? 0);
        select.appendChild(element);
      }
      select.addEventListener('change', () => {
        state.abstractValues[parameter.id] = Number(select.value);
        refreshSelectedEntry(state);
        renderRuntimePage(state);
      });
      control = select;
      break;
    }

    case 'Lookup':
    {
      const select = createElement('select', 'core-page__select');
      const options = resolveLookupChoices(parameter) ?? [];
      options.forEach((option, index) => {
        const element = createElement('option', '', option.label || option.value || `Option ${index + 1}`);
        element.value = String(index);
        element.selected = Number(value) === index;
        select.appendChild(element);
      });
      select.addEventListener('change', () => {
        state.abstractValues[parameter.id] = Number(select.value);
        refreshSelectedEntry(state);
        renderRuntimePage(state);
      });
      control = select;
      break;
    }

    default:
    {
      const input = createElement('input', 'core-page__input');
      input.type = 'number';
      input.value = String(value ?? parameter.defaultValue ?? 0);
      if (Number.isFinite(parameter.minValue))
      {
        input.min = String(parameter.minValue);
      }
      if (Number.isFinite(parameter.maxValue))
      {
        input.max = String(parameter.maxValue);
      }
      input.addEventListener('input', () => {
        state.abstractValues[parameter.id] = Number(input.value || 0);
        refreshSelectedEntry(state);
        renderRuntimePage(state);
      });
      control = input;
      break;
    }
  }

  field.appendChild(control);
  return field;
}

function createInspectPanel(state)
{
  const panel = createElement('section', 'core-page__inspect');
  const selected = getSelectedEntry(state);
  panel.append(
    createElement('p', 'core-page__section-eyebrow', 'Inspect and launch'),
    createElement('h2', 'core-page__inspect-title', selected?.spec?.displayName || 'Select a saved composite')
  );

  if (!selected)
  {
    panel.appendChild(createElement('p', 'core-page__empty-copy', 'Choose a saved composite entry to inspect its resolved payload and apply it to a segment.'));
    return panel;
  }

  panel.appendChild(createElement('p', 'core-page__inspect-copy', selected.spec.description || 'This saved composite can be launched directly from the core app.'));

  const controls = createElement('div', 'core-page__field-grid');
  controls.append(
    createTextField('Segment key', state.segmentKey, (value) => {
      state.segmentKey = value || DefaultCompositeSegmentKey;
    }),
    createNumberField('ms_per_tick context', state.millisecondsPerTick, (value) => {
      state.millisecondsPerTick = Math.max(1, value || DefaultCompositeMillisecondsPerTick);
      refreshSelectedEntry(state);
      renderRuntimePage(state);
    })
  );
  panel.appendChild(controls);

  if (state.usesMillisecondsPerTick)
  {
    const timingNotice = createElement('div', 'core-page__notice');
    timingNotice.setAttribute('data-tone', 'warning');
    timingNotice.appendChild(createElement('p', 'core-page__copy', 'This composite references ms_per_tick, so the timing field above changes the resolved runtime payload.'));
    panel.appendChild(timingNotice);
  }

  const parameterGrid = createElement('div', 'core-page__field-grid');
  const parameters = Array.isArray(selected.spec.abstractParameters) ? selected.spec.abstractParameters : [];
  if (parameters.length > 0)
  {
    for (const parameter of parameters)
    {
      parameterGrid.appendChild(createAbstractControl(parameter, state));
    }
    panel.appendChild(parameterGrid);
  }

  if (state.resolutionError)
  {
    const resolutionNotice = createElement('div', 'core-page__notice');
    resolutionNotice.setAttribute('data-tone', 'danger');
    resolutionNotice.appendChild(createElement('p', 'core-page__copy', state.resolutionError));
    panel.appendChild(resolutionNotice);
  }

  if (!state.validation.valid)
  {
    const validationNotice = createElement('div', 'core-page__notice');
    validationNotice.setAttribute('data-tone', 'danger');
    validationNotice.appendChild(createElement('p', 'core-page__copy', 'This saved composite did not validate against the live effect catalog.'));

    const issues = createElement('ul', 'core-page__issue-list');
    for (const issue of state.validation.issues ?? [])
    {
      issues.appendChild(createElement('li', '', `${issue.path}: ${issue.message}`));
    }
    validationNotice.appendChild(issues);
    panel.appendChild(validationNotice);
  }

  const actionRow = createElement('div', 'core-page__inspect-actions');
  actionRow.append(
    createButton(
      state.busyLabel || 'Apply to segment',
      'accent',
      async () => {
        await runAction(state, 'Applying saved composite', async () => {
          const applied = await applyCompositeRuntimeSelection(state.api, {
            segmentKey: state.segmentKey,
            resolvedStages: state.resolvedStages,
          });
          state.lastAppliedPayload = applied.payload;
          state.lastAppliedSnapshot = applied.snapshot;
        });
      },
      Boolean(state.busyLabel) || !Array.isArray(state.resolvedStages)
    ),
    createLink({ href: '/tools/composite/', label: 'Edit in Composite Studio', variant: 'ghost' })
  );
  panel.appendChild(actionRow);

  if (Array.isArray(state.resolvedStages))
  {
    panel.appendChild(createElement('p', 'core-page__resolved-summary', `Resolved ${state.resolvedStages.length} stage(s) for segment '${state.segmentKey || DefaultCompositeSegmentKey}'.`));
    const preview = createElement('pre', 'core-page__resolved-preview');
    preview.textContent = prettyJson(createCompositeRuntimePayload({
      segmentKey: state.segmentKey,
      resolvedStages: state.resolvedStages,
    }));
    panel.appendChild(preview);
  }

  if (state.lastAppliedPayload)
  {
    const appliedNotice = createElement('div', 'core-page__notice');
    appliedNotice.setAttribute('data-tone', 'success');
    appliedNotice.appendChild(createElement('p', 'core-page__copy', `Applied ${state.lastAppliedPayload.effectStages.length} stage(s) to segment '${state.lastAppliedPayload.segmentKey}'.`));
    if (state.lastAppliedSnapshot?.stateVersion !== undefined)
    {
      appliedNotice.appendChild(createElement('p', 'core-page__copy', `Latest rendering stateVersion: ${state.lastAppliedSnapshot.stateVersion}`));
    }
    panel.appendChild(appliedNotice);
  }

  return panel;
}

function createTextField(label, value, onChange)
{
  const field = createElement('label', 'core-page__field');
  field.appendChild(createElement('span', 'core-page__field-label', label));
  const input = createElement('input', 'core-page__input');
  input.type = 'text';
  input.value = value;
  input.addEventListener('input', () => onChange(input.value));
  field.appendChild(input);
  return field;
}

function createNumberField(label, value, onChange)
{
  const field = createElement('label', 'core-page__field');
  field.appendChild(createElement('span', 'core-page__field-label', label));
  const input = createElement('input', 'core-page__input');
  input.type = 'number';
  input.min = '1';
  input.step = '1';
  input.value = String(value);
  input.addEventListener('input', () => onChange(Number.parseInt(input.value || '0', 10)));
  field.appendChild(input);
  return field;
}

function renderRuntimePage(state)
{
  state.root.innerHTML = '';
  const page = createElement('div', 'core-page');
  page.appendChild(createHero(state));

  const issuesNotice = createIssuesNotice(state);
  if (issuesNotice)
  {
    page.appendChild(issuesNotice);
  }

  if (state.notice)
  {
    const notice = createElement('section', 'core-page__notice');
    notice.setAttribute('data-tone', 'success');
    notice.appendChild(createElement('p', 'core-page__copy', state.notice));
    page.appendChild(notice);
  }

  if (state.actionError)
  {
    const notice = createElement('section', 'core-page__notice');
    notice.setAttribute('data-tone', 'danger');
    notice.appendChild(createElement('p', 'core-page__copy', state.actionError));
    page.appendChild(notice);
  }

  const layout = createElement('div', 'core-page__layout');
  layout.append(createEntryList(state), createInspectPanel(state));
  page.appendChild(layout);

  const footer = createElement('section', 'core-page__panel');
  footer.append(
    createElement('p', 'core-page__section-eyebrow', 'Ownership split'),
    createElement('h2', 'core-page__section-title', 'Runtime in the core app, authoring in Tools'),
    createElement('p', 'core-page__footer-copy', 'Home, Effects, and Library now own the runtime-facing browse and launch flow for saved composites. Composite Studio remains the place for raw JSON editing, validation detail, and authoring changes.')
  );

  const links = createElement('div', 'core-page__footer-links');
  for (const link of state.page.footerLinks)
  {
    links.appendChild(createLink(link));
  }
  footer.appendChild(links);
  page.appendChild(footer);

  state.root.appendChild(page);
}

function renderLoading(root, page)
{
  root.innerHTML = `<section class="core-page"><section class="core-page__hero"><p class="core-page__eyebrow">${page.eyebrow}</p><h1 class="core-page__title">${page.title}</h1><p class="core-page__body">Loading the live effect catalog and saved composite entries.</p></section></section>`;
}

function renderError(root, page, error)
{
  root.innerHTML = `<section class="core-page"><section class="core-page__notice" data-tone="danger"><p class="core-page__section-eyebrow">${page.eyebrow}</p><h1 class="core-page__section-title">Runtime composite view unavailable</h1><p class="core-page__copy">${error?.message || 'The web UI could not initialize the runtime composite client.'}</p></section></section>`;
}

export async function bootstrapCompositeRuntimePage(documentRef = document)
{
  const context = readShellContext(documentRef);
  const page = PageConfigurations[context?.currentPage ?? ''];
  const root = context?.pageRoot ?? documentRef.querySelector('[data-shell-slot="page"]');

  if (!page || !root)
  {
    return;
  }

  renderLoading(root, page);

  try
  {
    const api = await createApi();
    const catalog = await loadCompositeRuntimeCatalog(api);
    const visibleEntries = page.entryLimit === null
      ? catalog.entries
      : catalog.entries.slice(0, page.entryLimit);
    const state = {
      root,
      api,
      page,
      effects: catalog.effects,
      effectsById: catalog.effectsById,
      entries: catalog.entries,
      visibleEntries,
      entryIssues: catalog.entryIssues,
      selectedEntryId: visibleEntries[0]?.entryId ?? null,
      abstractValues: {},
      validation: { valid: false, issues: [] },
      usesMillisecondsPerTick: false,
      resolvedStages: null,
      resolutionError: '',
      busyLabel: '',
      notice: '',
      actionError: '',
      segmentKey: DefaultCompositeSegmentKey,
      millisecondsPerTick: DefaultCompositeMillisecondsPerTick,
      lastAppliedPayload: null,
      lastAppliedSnapshot: null,
    };

    refreshSelectedEntry(state);
    renderRuntimePage(state);
  }
  catch (error)
  {
    renderError(root, page, error);
  }
}

if (typeof document !== 'undefined')
{
  void bootstrapCompositeRuntimePage();
}