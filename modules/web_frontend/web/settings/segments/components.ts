import type { SegmentDefinition } from '@shell/api/generated-client';

export interface SegmentOutputOption
{
  key: string;
  title: string;
  length: number;
}

export interface SegmentDraft extends SegmentDefinition
{
  active: boolean;
  enabled: boolean;
  renderMode: 'off' | 'effect' | 'external';
  paletteSource: string;
  effectId: string;
}

export interface SegmentListItemView
{
  segmentKey: string;
  title: string;
  outputs: string;
  coverage: string;
  active: boolean;
  activeSummary: string;
}

export interface SegmentListState
{
  items: SegmentListItemView[];
  selectedKey: string | null;
  emptyMessage: string;
}

export interface SegmentEditorState
{
  mode: 'empty' | 'create' | 'edit';
  draft: SegmentDraft | null;
  outputs: SegmentOutputOption[];
  title: string;
  subtitle: string;
  summary: string;
  stateLabel: string;
  stateTone: 'draft' | 'saved';
  canSave: boolean;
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

class PicoLedSegmentListElement extends HTMLElementBase
{
  private _state: SegmentListState = {
    items: [],
    selectedKey: null,
    emptyMessage: 'No segments are configured yet.',
  };

  setState(state: SegmentListState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const emptyTemplate = document.getElementById('segments-empty-template') as HTMLTemplateElement | null;
    const cardTemplate = document.getElementById('segments-card-template') as HTMLTemplateElement | null;

    if (!emptyTemplate || !cardTemplate)
    {
      return;
    }

    this.replaceChildren();

    if (this._state.items.length === 0)
    {
      const fragment = emptyTemplate.content.cloneNode(true) as DocumentFragment;
      const emptyNode = fragment.querySelector('.segments-empty');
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
      const card = fragment.querySelector('.segments-card') as HTMLElement;
      const toggle = fragment.querySelector('[data-action="toggle-active"]') as HTMLInputElement;
      const title = fragment.querySelector('[data-field="title"]') as HTMLElement;
      const key = fragment.querySelector('[data-field="key"]') as HTMLElement;
      const outputs = fragment.querySelector('[data-field="outputs"]') as HTMLElement;
      const coverage = fragment.querySelector('[data-field="coverage-chip"]') as HTMLElement;
      const activeSummary = fragment.querySelector('[data-field="active-summary"]') as HTMLElement;
      const inspect = fragment.querySelector('[data-action="inspect"]') as HTMLButtonElement;

      title.textContent = item.title;
      key.textContent = item.segmentKey;
      outputs.textContent = item.outputs;
      coverage.textContent = item.coverage;
      activeSummary.textContent = item.activeSummary;
      toggle.checked = item.active;
      card.classList.toggle('is-selected', item.segmentKey === this._state.selectedKey);

      const selectItem = () => emit(this, 'item-select', { key: item.segmentKey });
      card.addEventListener('click', selectItem);
      inspect.addEventListener('click', (event) => {
        event.stopPropagation();
        selectItem();
      });
      toggle.addEventListener('change', () => emit(this, 'item-active-toggle', { key: item.segmentKey, active: toggle.checked }));

      this.append(fragment);
    }
  }
}

class PicoLedSegmentEditorElement extends HTMLElementBase
{
  private _state: SegmentEditorState = {
    mode: 'empty',
    draft: null,
    outputs: [],
    title: 'Select a segment',
    subtitle: 'Choose a configured segment or start a new definition.',
    summary: '',
    stateLabel: 'Idle',
    stateTone: 'saved',
    canSave: false,
    canDelete: false,
  };

  setState(state: SegmentEditorState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const emptyTemplate = document.getElementById('segments-editor-empty-template') as HTMLTemplateElement | null;
    const editorTemplate = document.getElementById('segments-editor-template') as HTMLTemplateElement | null;
    const runTemplate = document.getElementById('segments-run-template') as HTMLTemplateElement | null;

    if (!emptyTemplate || !editorTemplate || !runTemplate)
    {
      return;
    }

    if (this._state.mode === 'empty' || !this._state.draft)
    {
      this.replaceChildren(emptyTemplate.content.cloneNode(true));
      return;
    }

    const fragment = editorTemplate.content.cloneNode(true) as DocumentFragment;
    const title = fragment.querySelector('[data-editor="title"]') as HTMLElement;
    const modeChip = fragment.querySelector('[data-editor="mode-chip"]') as HTMLElement;
    const subtitle = fragment.querySelector('[data-editor="subtitle"]') as HTMLElement;
    const form = fragment.querySelector('[data-role="segment-form"]') as HTMLFormElement;
    const titleInput = fragment.querySelector('[data-field="title"]') as HTMLInputElement;
    const keyInput = fragment.querySelector('[data-field="segmentKey"]') as HTMLInputElement;
    const runsHost = fragment.querySelector('[data-region="runs"]') as HTMLElement;
    const activeInput = fragment.querySelector('[data-field="active"]') as HTMLInputElement;
    const enabledInput = fragment.querySelector('[data-field="enabled"]') as HTMLInputElement;
    const renderModeInput = fragment.querySelector('[data-field="renderMode"]') as HTMLSelectElement;
    const paletteInput = fragment.querySelector('[data-field="paletteSource"]') as HTMLInputElement;
    const effectInput = fragment.querySelector('[data-field="effectId"]') as HTMLInputElement;
    const summary = fragment.querySelector('[data-editor="summary"]') as HTMLElement;
    const addRunButton = fragment.querySelector('[data-action="add-run"]') as HTMLButtonElement;
    const saveButton = fragment.querySelector('[data-action="save"]') as HTMLButtonElement;
    const resetButton = fragment.querySelector('[data-action="reset"]') as HTMLButtonElement;
    const duplicateButton = fragment.querySelector('[data-action="duplicate"]') as HTMLButtonElement;
    const deleteButton = fragment.querySelector('[data-action="remove"]') as HTMLButtonElement;

    title.textContent = this._state.title;
    modeChip.textContent = this._state.stateLabel;
    modeChip.dataset.tone = this._state.stateTone;
    subtitle.textContent = this._state.subtitle;
    titleInput.value = this._state.draft.title;
    keyInput.value = this._state.draft.segmentKey;
    activeInput.checked = this._state.draft.active;
    enabledInput.checked = this._state.draft.enabled;
    renderModeInput.value = this._state.draft.renderMode;
    paletteInput.value = this._state.draft.paletteSource;
    effectInput.value = this._state.draft.effectId;
    summary.textContent = this._state.summary;
    deleteButton.hidden = !this._state.canDelete;
    saveButton.disabled = !this._state.canSave;
    form.hidden = false;

    for (const [index, run] of this._state.draft.runs.entries())
    {
      const runFragment = runTemplate.content.cloneNode(true) as DocumentFragment;
      const outputSelect = runFragment.querySelector('[data-run-field="outputKey"]') as HTMLSelectElement;
      const startInput = runFragment.querySelector('[data-run-field="pixelStart"]') as HTMLInputElement;
      const lengthInput = runFragment.querySelector('[data-run-field="pixelLength"]') as HTMLInputElement;
      const removeButton = runFragment.querySelector('[data-action="remove-run"]') as HTMLButtonElement;

      for (const output of this._state.outputs)
      {
        const option = document.createElement('option');
        option.value = output.key;
        option.textContent = `${output.title} (${output.length}px)`;
        option.selected = output.key === run.outputKey;
        outputSelect.append(option);
      }

      startInput.value = String(run.pixelStart);
      lengthInput.value = String(run.pixelLength);

      outputSelect.addEventListener('change', () => emit(this, 'run-patch', { index, key: 'outputKey', value: outputSelect.value }));
      startInput.addEventListener('change', () => emit(this, 'run-patch', { index, key: 'pixelStart', value: Number.parseInt(startInput.value || '0', 10) }));
      lengthInput.addEventListener('change', () => emit(this, 'run-patch', { index, key: 'pixelLength', value: Number.parseInt(lengthInput.value || '1', 10) }));
      removeButton.addEventListener('click', () => emit(this, 'remove-run', { index }));

      runsHost.append(runFragment);
    }

    titleInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'title', value: titleInput.value }));
    keyInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'segmentKey', value: keyInput.value }));
    activeInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'active', value: activeInput.checked }));
    enabledInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'enabled', value: enabledInput.checked }));
    renderModeInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'renderMode', value: renderModeInput.value }));
    paletteInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'paletteSource', value: paletteInput.value }));
    effectInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'effectId', value: effectInput.value }));
    addRunButton.addEventListener('click', () => emit(this, 'add-run'));
    form.addEventListener('submit', (event) => {
      event.preventDefault();
      emit(this, 'save');
    });
    resetButton.addEventListener('click', () => emit(this, 'reset'));
    duplicateButton.addEventListener('click', () => emit(this, 'duplicate'));
    deleteButton.addEventListener('click', () => emit(this, 'delete'));

    this.replaceChildren(fragment);
  }
}

export function defineSegmentsElements()
{
  if (!customElements.get('picoled-segment-list'))
  {
    customElements.define('picoled-segment-list', PicoLedSegmentListElement);
  }

  if (!customElements.get('picoled-segment-editor'))
  {
    customElements.define('picoled-segment-editor', PicoLedSegmentEditorElement);
  }
}

if (typeof customElements !== 'undefined')
{
  defineSegmentsElements();
}