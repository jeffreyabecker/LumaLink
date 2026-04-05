import type { EffectParameterDescriptor } from '@shell/api/generated-client';

export interface PaletteStopDraft
{
  index: number;
  color: string;
}

export interface SavedPaletteDraft
{
  id: string;
  displayName: string;
  stops: string;
  stopDrafts: PaletteStopDraft[];
  available: boolean;
}

export interface PaletteCardView
{
  entryId: string;
  kind: 'saved' | 'builtin';
  title: string;
  key: string;
  summary: string;
  preview: string;
  curated: boolean;
}

export interface PaletteListState
{
  items: PaletteCardView[];
  selectedEntryId: string | null;
  emptyMessage: string;
}

export interface PaletteReadonlyState
{
  name: string;
  key: string;
  preview: string;
  summary: string;
  curated: boolean;
  parameters: EffectParameterDescriptor[];
}

export interface PaletteEditorState
{
  mode: 'empty' | 'draft' | 'readonly';
  title: string;
  subtitle: string;
  stateLabel: string;
  stateTone: 'empty' | 'draft' | 'saved';
  draft: SavedPaletteDraft | null;
  readonlyPalette: PaletteReadonlyState | null;
  canDelete: boolean;
}

function emit(element: HTMLElement, eventName: string, detail: Record<string, unknown> = {})
{
  element.dispatchEvent(new CustomEvent(eventName, {
    bubbles: true,
    detail,
  }));
}

const HTMLElementBase = (typeof HTMLElement === 'undefined' ? class {} : HTMLElement) as typeof HTMLElement;

class PicoLedPaletteListElement extends HTMLElementBase
{
  private _state: PaletteListState = {
    items: [],
    selectedEntryId: null,
    emptyMessage: 'No palettes are available.',
  };

  setState(state: PaletteListState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const emptyTemplate = document.getElementById('palettes-empty-template') as HTMLTemplateElement | null;
    const cardTemplate = document.getElementById('palette-card-template') as HTMLTemplateElement | null;

    if (!emptyTemplate || !cardTemplate)
    {
      return;
    }

    this.replaceChildren();

    if (this._state.items.length === 0)
    {
      const fragment = emptyTemplate.content.cloneNode(true) as DocumentFragment;
      const emptyNode = fragment.querySelector('.palettes-empty');
      if (emptyNode)
      {
        emptyNode.textContent = this._state.emptyMessage;
      }
      this.append(fragment);
      return;
    }

    for (const item of this._state.items)
    {
      const fragment = cardTemplate.content.cloneNode(true) as DocumentFragment;
      const card = fragment.querySelector('.palettes-card') as HTMLElement;
      const kindChip = fragment.querySelector('[data-field="kind-chip"]') as HTMLElement;
      const curatedChip = fragment.querySelector('[data-field="curated-chip"]') as HTMLElement;
      const title = fragment.querySelector('[data-field="title"]') as HTMLElement;
      const key = fragment.querySelector('[data-field="key"]') as HTMLElement;
      const preview = fragment.querySelector('[data-field="preview"]') as HTMLElement;
      const summary = fragment.querySelector('[data-field="summary"]') as HTMLElement;
      const inspectButton = fragment.querySelector('[data-action="inspect"]') as HTMLButtonElement;

      kindChip.textContent = item.kind === 'saved' ? 'Saved' : 'Animated';
      kindChip.dataset.kind = item.kind;
      curatedChip.hidden = !item.curated;
      title.textContent = item.title;
      key.textContent = item.key;
      preview.style.background = item.preview;
      summary.textContent = item.summary;
      card.classList.toggle('is-selected', item.entryId === this._state.selectedEntryId);

      const selectItem = () => emit(this, 'item-select', { entryId: item.entryId });
      card.addEventListener('click', selectItem);
      inspectButton.addEventListener('click', (event) => {
        event.stopPropagation();
        selectItem();
      });

      this.append(fragment);
    }
  }
}

class PicoLedPaletteEditorElement extends HTMLElementBase
{
  private _state: PaletteEditorState = {
    mode: 'empty',
    title: 'Select a palette',
    subtitle: 'Choose a saved or animated entry, or start a new draft.',
    stateLabel: 'Empty',
    stateTone: 'empty',
    draft: null,
    readonlyPalette: null,
    canDelete: false,
  };

  setState(state: PaletteEditorState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const editorTemplate = document.getElementById('palette-editor-template') as HTMLTemplateElement | null;
    const stopTemplate = document.getElementById('palette-stop-template') as HTMLTemplateElement | null;
    const parameterTemplate = document.getElementById('palette-parameter-template') as HTMLTemplateElement | null;

    if (!editorTemplate || !stopTemplate || !parameterTemplate)
    {
      return;
    }

    const fragment = editorTemplate.content.cloneNode(true) as DocumentFragment;
    const form = fragment.querySelector('[data-role="palette-form"]') as HTMLFormElement;
    const nameInput = fragment.querySelector('[data-field="display-name"]') as HTMLInputElement;
    const availableInput = fragment.querySelector('[data-field="available"]') as HTMLInputElement;
    const keyNode = fragment.querySelector('[data-editor="draft-key"]') as HTMLElement;
    const stopList = fragment.querySelector('[data-region="stops"]') as HTMLElement;
    const preview = fragment.querySelector('[data-editor="preview"]') as HTMLElement;
    const hint = fragment.querySelector('[data-editor="stops-hint"]') as HTMLElement;
    const saveButton = fragment.querySelector('[data-action="save"]') as HTMLButtonElement;
    const resetButton = fragment.querySelector('[data-action="reset"]') as HTMLButtonElement;
    const duplicateButton = fragment.querySelector('[data-action="duplicate"]') as HTMLButtonElement;
    const deleteButton = fragment.querySelector('[data-action="remove"]') as HTMLButtonElement;
    const addStopButton = fragment.querySelector('[data-action="add-stop"]') as HTMLButtonElement;
    const readonlyPanel = fragment.querySelector('[data-editor="readonly"]') as HTMLElement;
    const readonlyName = fragment.querySelector('[data-readonly="name"]') as HTMLElement;
    const readonlyKey = fragment.querySelector('[data-readonly="key"]') as HTMLElement;
    const readonlyPreview = fragment.querySelector('[data-readonly="preview"]') as HTMLElement;
    const readonlySummary = fragment.querySelector('[data-readonly="summary"]') as HTMLElement;
    const readonlyCurated = fragment.querySelector('[data-readonly="curated"]') as HTMLInputElement;
    const readonlyParameters = fragment.querySelector('[data-readonly="parameters"]') as HTMLElement;
    const duplicateReadonlyButton = fragment.querySelector('[data-action="duplicate-readonly"]') as HTMLButtonElement;
    const emptyState = fragment.querySelector('[data-editor="empty"]') as HTMLElement;

    form.hidden = this._state.mode !== 'draft';
    readonlyPanel.hidden = this._state.mode !== 'readonly';
    emptyState.hidden = this._state.mode !== 'empty';

    if (this._state.draft)
    {
      nameInput.value = this._state.draft.displayName;
      availableInput.checked = this._state.draft.available;
      keyNode.textContent = this._state.draft.id ? `palettes/stops/${this._state.draft.id}` : 'Generated on save';
      preview.style.background = buildGradient(this._state.draft.stopDrafts);
      hint.textContent = this._state.draft.stopDrafts.length > 0 ? `${this._state.draft.stopDrafts.length} stop${this._state.draft.stopDrafts.length === 1 ? '' : 's'}.` : 'Add at least one stop.';

      for (const [index, stop] of this._state.draft.stopDrafts.entries())
      {
        const stopFragment = stopTemplate.content.cloneNode(true) as DocumentFragment;
        const row = stopFragment.querySelector('.palettes-stop-row') as HTMLElement;
        const indexInput = stopFragment.querySelector('[data-stop-field="index"]') as HTMLInputElement;
        const colorPicker = stopFragment.querySelector('[data-stop-field="color-picker"]') as HTMLInputElement;
        const colorInput = stopFragment.querySelector('[data-stop-field="color"]') as HTMLInputElement;
        const removeButton = stopFragment.querySelector('[data-action="remove-stop"]') as HTMLButtonElement;

        row.dataset.stopIndex = String(index);
        indexInput.value = String(stop.index);
        colorPicker.value = normalizeColor(stop.color);
        colorInput.value = stop.color;

        indexInput.addEventListener('change', () => emit(this, 'stop-patch', { index, key: 'index', value: Number.parseInt(indexInput.value || '0', 10) }));
        colorPicker.addEventListener('change', () => emit(this, 'stop-patch', { index, key: 'color', value: normalizeColor(colorPicker.value).slice(1) }));
        colorInput.addEventListener('change', () => emit(this, 'stop-patch', { index, key: 'color', value: colorInput.value }));
        removeButton.addEventListener('click', () => emit(this, 'remove-stop', { index }));
        stopList.append(stopFragment);
      }
    }

    if (this._state.readonlyPalette)
    {
      readonlyName.textContent = this._state.readonlyPalette.name;
      readonlyKey.textContent = this._state.readonlyPalette.key;
      readonlyPreview.style.background = this._state.readonlyPalette.preview;
      readonlySummary.textContent = this._state.readonlyPalette.summary;
      readonlyCurated.checked = this._state.readonlyPalette.curated;

      for (const parameter of this._state.readonlyPalette.parameters)
      {
        const parameterFragment = parameterTemplate.content.cloneNode(true) as DocumentFragment;
        const name = parameterFragment.querySelector('[data-field="name"]') as HTMLElement;
        const detail = parameterFragment.querySelector('[data-field="detail"]') as HTMLElement;
        name.textContent = parameter.displayName || parameter.id;
        detail.textContent = parameter.valueType || 'runtime parameter';
        readonlyParameters.append(parameterFragment);
      }
    }

    nameInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'displayName', value: nameInput.value }));
    availableInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'available', value: availableInput.checked }));
    addStopButton.addEventListener('click', () => emit(this, 'add-stop'));
    form.addEventListener('submit', (event) => {
      event.preventDefault();
      emit(this, 'save');
    });
    resetButton.addEventListener('click', () => emit(this, 'reset'));
    duplicateButton.addEventListener('click', () => emit(this, 'duplicate'));
    deleteButton.addEventListener('click', () => emit(this, 'delete'));
    deleteButton.hidden = !this._state.canDelete;
    saveButton.disabled = this._state.draft === null;
    readonlyCurated.addEventListener('change', () => emit(this, 'readonly-curation-change', { curated: readonlyCurated.checked }));
    duplicateReadonlyButton.addEventListener('click', () => emit(this, 'duplicate-readonly'));

    this.replaceChildren(fragment);
  }
}

function normalizeColor(value: string)
{
  const compact = value.trim().replace(/^#/, '').toUpperCase();
  const normalized = compact.length === 6 ? compact : compact.padEnd(6, '0').slice(0, 6);
  return `#${normalized}`;
}

function buildGradient(stops: PaletteStopDraft[])
{
  if (stops.length === 0)
  {
    return 'linear-gradient(90deg, #0f172a, #1e293b)';
  }

  const sortedStops = [...stops].sort((left, right) => left.index - right.index);
  const parts = sortedStops.map((stop) => `${normalizeColor(stop.color)} ${Math.max(0, Math.min(100, Math.round((stop.index / 255) * 100)))}%`);
  return `linear-gradient(90deg, ${parts.join(', ')})`;
}

export function definePalettesElements()
{
  if (!customElements.get('picoled-palette-list'))
  {
    customElements.define('picoled-palette-list', PicoLedPaletteListElement);
  }

  if (!customElements.get('picoled-palette-editor'))
  {
    customElements.define('picoled-palette-editor', PicoLedPaletteEditorElement);
  }
}

if (typeof customElements !== 'undefined')
{
  definePalettesElements();
}