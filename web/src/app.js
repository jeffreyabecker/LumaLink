import { createApi } from './api/catalog.js';

function formatPaletteMode(effect)
{
  if (!effect)
  {
    return 'Palette-driven';
  }

  return 'Palette-driven';
}

function createDefaultValue(parameter)
{
  if (parameter.initialValue !== undefined)
  {
    return parameter.initialValue;
  }

  switch (parameter.valueType)
  {
    case 'float':
      return 0;
    case 'boolean':
      return false;
    case 'enum':
      return parameter.options?.[0]?.id || '';
    case 'color':
      return '#ffffff';
    case 'integer':
    default:
      return 0;
  }
}

function inferControlType(parameter)
{
  if (parameter.controlType && parameter.controlType !== 'auto')
  {
    return parameter.controlType;
  }

  switch (parameter.valueType)
  {
    case 'boolean':
      return 'radio';
    case 'enum':
      return (parameter.options || []).length <= 3 ? 'radio' : 'select';
    case 'color':
      return 'color-picker';
    case 'float':
    case 'integer':
    default:
      return 'numeric';
  }
}

function normalizeParameter(parameter)
{
  return {
    id: parameter.id || '',
    displayName: parameter.displayName || parameter.id || 'Parameter',
    icon: parameter.icon || '',
    valueType: parameter.valueType || 'integer',
    controlType: parameter.controlType || 'auto',
    initialValue: parameter.initialValue,
    minValue: parameter.minValue,
    maxValue: parameter.maxValue,
    unit: parameter.unit || '',
    options: Array.isArray(parameter.options) ? parameter.options : []
  };
}

function normalizeEffect(effect)
{
  return {
    id: effect.id || '',
    displayName: effect.displayName || effect.id || 'Unnamed Effect',
    sourceModule: effect.sourceModule || 'unknown',
    description: effect.description || '',
    tags: effect.tags || '',
    parameters: Array.isArray(effect.parameters) ? effect.parameters.map(normalizeParameter) : []
  };
}

function createLabeledShell(parameter)
{
  const shell = document.createElement('section');
  shell.className = 'parameter-card';

  const header = document.createElement('div');
  header.className = 'parameter-header';

  const title = document.createElement('h3');
  title.className = 'parameter-title';
  title.textContent = parameter.displayName;

  const meta = document.createElement('div');
  meta.className = 'parameter-meta';
  meta.textContent = `${parameter.id} • ${parameter.valueType} • ${inferControlType(parameter)}`;

  header.append(title, meta);
  shell.appendChild(header);

  return shell;
}

function createRadioOption(name, optionValue, displayName, checked, onCommit)
{
  const label = document.createElement('label');
  label.className = 'radio-option';

  const input = document.createElement('input');
  input.type = 'radio';
  input.name = name;
  input.value = String(optionValue);
  input.checked = checked;
  input.addEventListener('change', () =>
  {
    if (input.checked)
    {
      onCommit(optionValue);
    }
  });

  const text = document.createElement('span');
  text.textContent = displayName;

  label.append(input, text);
  return label;
}

function createParameterControl(parameter, value, onCommit)
{
  const controlType = inferControlType(parameter);

  if (controlType === 'slider')
  {
    const wrap = document.createElement('div');
    wrap.className = 'slider-wrap';

    const input = document.createElement('input');
    input.type = 'range';
    input.min = String(parameter.minValue ?? 0);
    input.max = String(parameter.maxValue ?? 100);
    input.step = parameter.valueType === 'float' ? '0.01' : '1';
    input.value = String(value);

    const readout = document.createElement('output');
    readout.className = 'slider-readout';
    readout.value = String(value);
    readout.textContent = `${value}${parameter.unit ? ` ${parameter.unit}` : ''}`;

    input.addEventListener('input', () =>
    {
      const nextValue = parameter.valueType === 'float' ? Number.parseFloat(input.value) : Number.parseInt(input.value, 10);
      readout.value = String(nextValue);
      readout.textContent = `${nextValue}${parameter.unit ? ` ${parameter.unit}` : ''}`;
      onCommit(nextValue);
    });

    wrap.append(input, readout);
    return wrap;
  }

  if (controlType === 'numeric')
  {
    const input = document.createElement('input');
    input.className = 'textish-input';
    input.type = 'number';
    input.min = String(parameter.minValue ?? 0);
    input.max = String(parameter.maxValue ?? 100);
    input.step = parameter.valueType === 'float' ? '0.01' : '1';
    input.value = String(value);
    input.addEventListener('input', () =>
    {
      onCommit(parameter.valueType === 'float' ? Number.parseFloat(input.value) : Number.parseInt(input.value, 10));
    });
    return input;
  }

  if (controlType === 'color-picker')
  {
    const input = document.createElement('input');
    input.className = 'color-input';
    input.type = 'color';
    input.value = typeof value === 'string' ? value : '#ffffff';
    input.addEventListener('input', () => onCommit(input.value));
    return input;
  }

  if (controlType === 'select')
  {
    const select = document.createElement('select');
    select.className = 'textish-input';
    for (const option of parameter.options || [])
    {
      const element = document.createElement('option');
      element.value = option.id;
      element.textContent = option.displayName;
      select.appendChild(element);
    }
    select.value = String(value);
    select.addEventListener('change', () => onCommit(select.value));
    return select;
  }

  const radioGroup = document.createElement('div');
  radioGroup.className = 'radio-group';
  if (parameter.valueType === 'boolean')
  {
    radioGroup.append(
      createRadioOption(parameter.id, true, 'On', value === true, onCommit),
      createRadioOption(parameter.id, false, 'Off', value === false, onCommit)
    );
    return radioGroup;
  }

  for (const option of parameter.options || [])
  {
    radioGroup.appendChild(
      createRadioOption(parameter.id, option.id, option.displayName, value === option.id, onCommit)
    );
  }
  return radioGroup;
}

function createParameterCard(parameter, value, onCommit)
{
  const shell = createLabeledShell(parameter);
  shell.appendChild(createParameterControl(parameter, value, onCommit));
  return shell;
}

function buildCommandPreview(segmentKey, effectId, parameterValues)
{
  return {
    kind: 'command',
    id: 'command.rendering.segment.effect-stage.set',
    payload: {
      segmentKey,
      stageIndex: 0,
      effectStage: {
        effectId,
        enabled: true,
        parameters: Object.entries(parameterValues).map(([id, value]) => ({
          id,
          value
        }))
      }
    }
  };
}

function renderLoadedState(root, catalog)
{
  const effects = catalog.effects || [];
  let selectedEffectId = effects[0]?.id || '';
  const segmentKey = 'main';
  const parameterValues = Object.create(null);

  function selectedEffect()
  {
    return effects.find((effect) => effect.id === selectedEffectId) || effects[0] || null;
  }

  function resetValues(effect)
  {
    for (const key of Object.keys(parameterValues))
    {
      delete parameterValues[key];
    }

    for (const parameter of effect?.parameters || [])
    {
      parameterValues[parameter.id] = createDefaultValue(parameter);
    }
  }

  resetValues(selectedEffect());

  function rerender()
  {
    const effect = selectedEffect();
    if (!effect)
    {
      root.innerHTML = '<section class="empty-state"><h1>No effects available</h1><p>The catalog returned no effect registrations.</p></section>';
      return;
    }

    root.innerHTML = '';

    const shell = document.createElement('div');
    shell.className = 'app-shell';

    const hero = document.createElement('section');
    hero.className = 'hero';
    hero.innerHTML = `
      <div>
        <p class="eyebrow">Effect Catalog UI Contract</p>
        <h1>Render HTML controls from effect metadata.</h1>
        <p class="hero-copy">This inspector consumes <code>controlType</code>, <code>valueType</code>, ranges, options, and defaults from the effect catalog so the UI does not hardcode per-effect forms.</p>
      </div>
      <div class="hero-status ${catalog.source === 'demo' ? 'is-demo' : 'is-live'}">
        <span>${catalog.source === 'demo' ? 'Demo fallback' : 'Live endpoint'}</span>
        <strong>${catalog.endpointLabel}</strong>
      </div>
    `;

    const layout = document.createElement('div');
    layout.className = 'layout';

    const inspector = document.createElement('section');
    inspector.className = 'panel';

    const picker = document.createElement('div');
    picker.className = 'panel-header';

    const pickerLabel = document.createElement('label');
    pickerLabel.className = 'stack-label';
    pickerLabel.textContent = 'Effect registration';

    const pickerSelect = document.createElement('select');
    pickerSelect.className = 'textish-input';
    for (const item of effects)
    {
      const option = document.createElement('option');
      option.value = item.id;
      option.textContent = item.displayName;
      pickerSelect.appendChild(option);
    }
    pickerSelect.value = selectedEffectId;
    pickerSelect.addEventListener('change', () =>
    {
      selectedEffectId = pickerSelect.value;
      resetValues(selectedEffect());
      rerender();
    });

    pickerLabel.appendChild(pickerSelect);
    picker.appendChild(pickerLabel);

    const effectMeta = document.createElement('div');
    effectMeta.className = 'effect-meta-grid';
    effectMeta.innerHTML = `
      <article>
        <span>Effect ID</span>
        <strong>${effect.id}</strong>
      </article>
      <article>
        <span>Source module</span>
        <strong>${effect.sourceModule}</strong>
      </article>
      <article>
        <span>Palette mode</span>
        <strong>${formatPaletteMode(effect)}</strong>
      </article>
      <article>
        <span>Tags</span>
        <strong>${effect.tags || 'none'}</strong>
      </article>
    `;

    const description = document.createElement('p');
    description.className = 'effect-description';
    description.textContent = effect.description || 'No description provided.';

    const parameterGrid = document.createElement('div');
    parameterGrid.className = 'parameter-grid';
    for (const parameter of effect.parameters || [])
    {
      parameterGrid.appendChild(
        createParameterCard(parameter, parameterValues[parameter.id], (nextValue) =>
        {
          parameterValues[parameter.id] = nextValue;
          rerender();
        })
      );
    }

    inspector.append(picker, effectMeta, description, parameterGrid);

    const preview = document.createElement('section');
    preview.className = 'panel preview-panel';
    preview.innerHTML = `
      <div class="panel-header panel-header-split">
        <div>
          <p class="stack-label">Generated control payload</p>
          <h2>Command preview</h2>
        </div>
        <span class="chip">${(effect.parameters || []).length} params</span>
      </div>
    `;

    const note = document.createElement('p');
    note.className = 'preview-note';
    note.textContent = 'This page renders the controls and previews the command envelope the UI would emit. It does not post mutations yet because the HTTP effect/state surface is still under construction.';

    const code = document.createElement('pre');
    code.className = 'code-preview';
    code.textContent = JSON.stringify(buildCommandPreview(segmentKey, effect.id, parameterValues), null, 2);

    preview.append(note, code);

    layout.append(inspector, preview);
    shell.append(hero, layout);
    root.appendChild(shell);
  }

  rerender();
}

function renderLoading(root)
{
  root.innerHTML = '<section class="empty-state"><h1>Loading effect catalog</h1><p>Fetching effect descriptors and preparing control metadata.</p></section>';
}

function renderError(root, error)
{
  root.innerHTML = `
    <section class="empty-state">
      <h1>Effect catalog unavailable</h1>
      <p>${error?.message || 'The web UI could not load the effect catalog.'}</p>
    </section>
  `;
}

export async function renderApp(root)
{
  renderLoading(root);

  try
  {
    const api = await createApi();
    const payload = await api.effects.catalog.get();
    const effects = Array.isArray(payload?.effects) ? payload.effects.map(normalizeEffect) : [];
    renderLoadedState(root, { source: 'live', endpointLabel: 'effects.catalog.get', effects });
  }
  catch (error)
  {
    renderError(root, error);
  }
}
