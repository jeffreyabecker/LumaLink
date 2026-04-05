import type { ScalarValue } from '@shell/api/generated-client';

export interface SceneCardView {
  id: string;
  title: string;
  key: string;
  summary: string;
  sourceLabel: string;
  sourceTone: 'default' | 'legacy';
  curated: boolean;
}

export interface SceneListState {
  items: SceneCardView[];
  selectedKey: string | null;
  emptyMessage: string;
}

export interface SceneParameterDraft {
  id: string;
  displayName: string;
  type: 'Slider' | 'Toggle' | 'Select' | 'Lookup';
  icon: string;
  unit: string;
  minValue: string;
  maxValue: string;
  defaultValue: string;
  builtInType: string;
  defaultChoice: string;
  choicesText: string;
}

export interface SceneStageDraft {
  effectId: string;
  parametersText: string;
}

export interface SceneDraft {
  id: string;
  displayName: string;
  description: string;
  tagsText: string;
  curated: boolean;
  abstractParameters: SceneParameterDraft[];
  stages: SceneStageDraft[];
}

export interface SceneEffectOption {
  id: string;
  label: string;
  hint: string;
}

export interface SceneValidationView {
  tone: 'success' | 'warm' | 'default';
  text: string;
}

export interface SceneRuntimeControlView {
  label: string;
  value: string;
  meta: string;
}

export interface SceneEditorState {
  mode: 'empty' | 'create' | 'edit';
  draft: SceneDraft | null;
  effectOptions: SceneEffectOption[];
  canDelete: boolean;
  canDuplicate: boolean;
  legacyNote: string;
  validationTone: 'success' | 'warm';
  validationLabel: string;
  validationItems: SceneValidationView[];
  runtimeControls: SceneRuntimeControlView[];
  sceneSpecText: string;
  payloadText: string;
  resolutionNote: string;
}

function emit(element: HTMLElement, eventName: string, detail: Record<string, unknown> = {})
{
  element.dispatchEvent(new CustomEvent(eventName, {
    bubbles: true,
    detail,
  }));
}

function setTone(node: HTMLElement, tone: string, label: string)
{
  node.dataset.tone = tone;
  node.textContent = label;
}

const HTMLElementBase = (typeof HTMLElement === 'undefined' ? class {} : HTMLElement) as typeof HTMLElement;

class PicoLedSceneListElement extends HTMLElementBase
{
  private _state: SceneListState = {
    items: [],
    selectedKey: null,
    emptyMessage: 'No saved scenes yet.',
  };

  setState(state: SceneListState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const emptyTemplate = document.getElementById('scenes-empty-template') as HTMLTemplateElement | null;
    const cardTemplate = document.getElementById('scene-card-template') as HTMLTemplateElement | null;
    if (!emptyTemplate || !cardTemplate)
    {
      return;
    }

    this.replaceChildren();
    if (this._state.items.length === 0)
    {
      const fragment = emptyTemplate.content.cloneNode(true) as DocumentFragment;
      const emptyNode = fragment.querySelector('.scenes-empty');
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
      const card = fragment.querySelector('.scenes-card') as HTMLElement;
      const title = fragment.querySelector('[data-field="title"]') as HTMLElement;
      const key = fragment.querySelector('[data-field="key"]') as HTMLElement;
      const sourceChip = fragment.querySelector('[data-field="source-chip"]') as HTMLElement;
      const curatedChip = fragment.querySelector('[data-field="curation-chip"]') as HTMLElement;
      const summary = fragment.querySelector('[data-field="summary"]') as HTMLElement;
      const inspect = fragment.querySelector('[data-action="inspect"]') as HTMLButtonElement;

      title.textContent = item.title;
      key.textContent = item.key;
      sourceChip.textContent = item.sourceLabel;
      sourceChip.dataset.tone = item.sourceTone;
      curatedChip.hidden = !item.curated;
      summary.textContent = item.summary;
      card.classList.toggle('is-selected', item.id === this._state.selectedKey);

      const selectScene = () => emit(this, 'item-select', { key: item.id });
      card.addEventListener('click', selectScene);
      inspect.addEventListener('click', (event) => {
        event.stopPropagation();
        selectScene();
      });

      this.append(fragment);
    }
  }
}

class PicoLedSceneEditorElement extends HTMLElementBase
{
  private _state: SceneEditorState = {
    mode: 'empty',
    draft: null,
    effectOptions: [],
    canDelete: false,
    canDuplicate: false,
    legacyNote: '',
    validationTone: 'warm',
    validationLabel: 'Needs attention',
    validationItems: [],
    runtimeControls: [],
    sceneSpecText: '',
    payloadText: '',
    resolutionNote: '',
  };

  setState(state: SceneEditorState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const editorTemplate = document.getElementById('scene-editor-template') as HTMLTemplateElement | null;
    const parameterTemplate = document.getElementById('scene-parameter-template') as HTMLTemplateElement | null;
    const stageTemplate = document.getElementById('scene-stage-template') as HTMLTemplateElement | null;
    const validationTemplate = document.getElementById('scene-validation-template') as HTMLTemplateElement | null;
    const runtimeTemplate = document.getElementById('scene-runtime-control-template') as HTMLTemplateElement | null;
    if (!editorTemplate || !parameterTemplate || !stageTemplate || !validationTemplate || !runtimeTemplate)
    {
      return;
    }

    const fragment = editorTemplate.content.cloneNode(true) as DocumentFragment;
    const legacyNote = fragment.querySelector('[data-editor="legacy-note"]') as HTMLElement;
    const emptyState = fragment.querySelector('[data-editor="empty"]') as HTMLElement;
    const form = fragment.querySelector('[data-role="scene-form"]') as HTMLFormElement;
    const displayNameInput = fragment.querySelector('[data-field="display-name"]') as HTMLInputElement;
    const idInput = fragment.querySelector('[data-field="id"]') as HTMLInputElement;
    const descriptionInput = fragment.querySelector('[data-field="description"]') as HTMLTextAreaElement;
    const tagsInput = fragment.querySelector('[data-field="tags"]') as HTMLInputElement;
    const curatedInput = fragment.querySelector('[data-field="curated"]') as HTMLInputElement;
    const parameterHost = fragment.querySelector('[data-region="parameter-list"]') as HTMLElement;
    const stageHost = fragment.querySelector('[data-region="stage-list"]') as HTMLElement;
    const addParameterButton = fragment.querySelector('[data-action="add-parameter"]') as HTMLButtonElement;
    const addStageButton = fragment.querySelector('[data-action="add-stage"]') as HTMLButtonElement;
    const resetButton = fragment.querySelector('[data-action="reset"]') as HTMLButtonElement;
    const duplicateButton = fragment.querySelector('[data-action="duplicate"]') as HTMLButtonElement;
    const removeButton = fragment.querySelector('[data-action="remove"]') as HTMLButtonElement;
    const derivedHost = fragment.querySelector('[data-editor="derived"]') as HTMLElement;
    const validationChip = fragment.querySelector('[data-preview="validation-chip"]') as HTMLElement;
    const validationHost = fragment.querySelector('[data-region="validation"]') as HTMLElement;
    const runtimeHost = fragment.querySelector('[data-region="runtime-controls"]') as HTMLElement;
    const specNode = fragment.querySelector('[data-preview="scene-spec"]') as HTMLElement;
    const payloadNode = fragment.querySelector('[data-preview="payload"]') as HTMLElement;
    const resolutionNote = fragment.querySelector('[data-preview="resolution-note"]') as HTMLElement;

    emptyState.hidden = this._state.mode !== 'empty';
    form.hidden = this._state.mode === 'empty';
    derivedHost.hidden = this._state.mode === 'empty';
    legacyNote.hidden = this._state.legacyNote.length === 0;
    legacyNote.textContent = this._state.legacyNote;
    setTone(validationChip, this._state.validationTone, this._state.validationLabel);
    specNode.textContent = this._state.sceneSpecText;
    payloadNode.textContent = this._state.payloadText;
    resolutionNote.textContent = this._state.resolutionNote;
    removeButton.hidden = !this._state.canDelete;
    duplicateButton.hidden = !this._state.canDuplicate;

    if (this._state.draft)
    {
      displayNameInput.value = this._state.draft.displayName;
      idInput.value = this._state.draft.id;
      descriptionInput.value = this._state.draft.description;
      tagsInput.value = this._state.draft.tagsText;
      curatedInput.checked = this._state.draft.curated;

      for (const [index, parameter] of this._state.draft.abstractParameters.entries())
      {
        const paramFragment = parameterTemplate.content.cloneNode(true) as DocumentFragment;
        const ordinal = paramFragment.querySelector('[data-field="ordinal"]') as HTMLElement;
        const summary = paramFragment.querySelector('[data-field="summary"]') as HTMLElement;
        const removeParam = paramFragment.querySelector('[data-action="remove-parameter"]') as HTMLButtonElement;
        const displayName = paramFragment.querySelector('[data-param-field="displayName"]') as HTMLInputElement;
        const id = paramFragment.querySelector('[data-param-field="id"]') as HTMLInputElement;
        const type = paramFragment.querySelector('[data-param-field="type"]') as HTMLSelectElement;
        const icon = paramFragment.querySelector('[data-param-field="icon"]') as HTMLInputElement;
        const unit = paramFragment.querySelector('[data-param-field="unit"]') as HTMLInputElement;
        const minValue = paramFragment.querySelector('[data-param-field="minValue"]') as HTMLInputElement;
        const maxValue = paramFragment.querySelector('[data-param-field="maxValue"]') as HTMLInputElement;
        const defaultValue = paramFragment.querySelector('[data-param-field="defaultValue"]') as HTMLInputElement;
        const builtInType = paramFragment.querySelector('[data-param-field="builtInType"]') as HTMLInputElement;
        const defaultChoice = paramFragment.querySelector('[data-param-field="defaultChoice"]') as HTMLInputElement;
        const choicesText = paramFragment.querySelector('[data-param-field="choicesText"]') as HTMLTextAreaElement;
        const minRole = paramFragment.querySelector('[data-param-role="min"]') as HTMLElement;
        const maxRole = paramFragment.querySelector('[data-param-role="max"]') as HTMLElement;
        const defaultRole = paramFragment.querySelector('[data-param-role="default"]') as HTMLElement;
        const builtInRole = paramFragment.querySelector('[data-param-role="builtInType"]') as HTMLElement;
        const defaultChoiceRole = paramFragment.querySelector('[data-param-role="defaultChoice"]') as HTMLElement;
        const choicesRole = paramFragment.querySelector('[data-param-role="choices"]') as HTMLElement;

        ordinal.textContent = `Control ${index + 1}`;
        summary.textContent = parameter.type;
        displayName.value = parameter.displayName;
        id.value = parameter.id;
        icon.value = parameter.icon;
        unit.value = parameter.unit;
        minValue.value = parameter.minValue;
        maxValue.value = parameter.maxValue;
        defaultValue.value = parameter.defaultValue;
        builtInType.value = parameter.builtInType;
        defaultChoice.value = parameter.defaultChoice;
        choicesText.value = parameter.choicesText;

        for (const option of ['Slider', 'Toggle', 'Select', 'Lookup'] as const)
        {
          const optionNode = document.createElement('option');
          optionNode.value = option;
          optionNode.textContent = option;
          optionNode.selected = option === parameter.type;
          type.append(optionNode);
        }

        const isSlider = parameter.type === 'Slider';
        const isToggle = parameter.type === 'Toggle';
        const isSelect = parameter.type === 'Select';
        const isLookup = parameter.type === 'Lookup';
        minRole.hidden = !isSlider;
        maxRole.hidden = !isSlider;
        defaultRole.hidden = !(isSlider || isToggle || isSelect);
        builtInRole.hidden = !isLookup;
        defaultChoiceRole.hidden = !(isLookup || isSelect);
        choicesRole.hidden = !(isSelect || isLookup);

        displayName.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'displayName', value: displayName.value }));
        id.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'id', value: id.value }));
        type.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'type', value: type.value }));
        icon.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'icon', value: icon.value }));
        unit.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'unit', value: unit.value }));
        minValue.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'minValue', value: minValue.value }));
        maxValue.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'maxValue', value: maxValue.value }));
        defaultValue.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'defaultValue', value: defaultValue.value }));
        builtInType.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'builtInType', value: builtInType.value }));
        defaultChoice.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'defaultChoice', value: defaultChoice.value }));
        choicesText.addEventListener('change', () => emit(this, 'parameter-patch', { index, key: 'choicesText', value: choicesText.value }));
        removeParam.addEventListener('click', () => emit(this, 'parameter-remove', { index }));

        parameterHost.append(paramFragment);
      }

      for (const [index, stage] of this._state.draft.stages.entries())
      {
        const stageFragment = stageTemplate.content.cloneNode(true) as DocumentFragment;
        const ordinal = stageFragment.querySelector('[data-field="ordinal"]') as HTMLElement;
        const kind = stageFragment.querySelector('[data-field="stage-kind"]') as HTMLElement;
        const effect = stageFragment.querySelector('[data-stage-field="effectId"]') as HTMLSelectElement;
        const effectHint = stageFragment.querySelector('[data-stage-field="effect-hint"]') as HTMLElement;
        const parameters = stageFragment.querySelector('[data-stage-field="parametersText"]') as HTMLTextAreaElement;
        const moveUp = stageFragment.querySelector('[data-action="move-stage-up"]') as HTMLButtonElement;
        const moveDown = stageFragment.querySelector('[data-action="move-stage-down"]') as HTMLButtonElement;
        const removeStage = stageFragment.querySelector('[data-action="remove-stage"]') as HTMLButtonElement;

        ordinal.textContent = `Stage ${index}`;
        kind.textContent = index === 0 ? 'Source stage' : 'Filter or overlay stage';
        parameters.value = stage.parametersText;

        for (const option of this._state.effectOptions)
        {
          const optionNode = document.createElement('option');
          optionNode.value = option.id;
          optionNode.textContent = option.label;
          optionNode.selected = option.id === stage.effectId;
          effect.append(optionNode);
        }

        effectHint.textContent = this._state.effectOptions.find((entry) => entry.id === stage.effectId)?.hint ?? 'Choose an effect from the live catalog.';
        moveUp.disabled = index === 0;
        moveDown.disabled = index === this._state.draft.stages.length - 1;

        effect.addEventListener('change', () => emit(this, 'stage-patch', { index, key: 'effectId', value: effect.value }));
        parameters.addEventListener('change', () => emit(this, 'stage-patch', { index, key: 'parametersText', value: parameters.value }));
        moveUp.addEventListener('click', () => emit(this, 'stage-move', { index, direction: -1 }));
        moveDown.addEventListener('click', () => emit(this, 'stage-move', { index, direction: 1 }));
        removeStage.addEventListener('click', () => emit(this, 'stage-remove', { index }));

        stageHost.append(stageFragment);
      }
    }

    for (const item of this._state.validationItems)
    {
      const validationFragment = validationTemplate.content.cloneNode(true) as DocumentFragment;
      const tone = validationFragment.querySelector('[data-field="tone"]') as HTMLElement;
      const text = validationFragment.querySelector('[data-field="text"]') as HTMLElement;
      setTone(tone, item.tone, item.tone === 'success' ? 'OK' : item.tone === 'warm' ? 'Check' : 'Info');
      text.textContent = item.text;
      validationHost.append(validationFragment);
    }

    for (const item of this._state.runtimeControls)
    {
      const runtimeFragment = runtimeTemplate.content.cloneNode(true) as DocumentFragment;
      const label = runtimeFragment.querySelector('[data-field="label"]') as HTMLElement;
      const value = runtimeFragment.querySelector('[data-field="value"]') as HTMLElement;
      const meta = runtimeFragment.querySelector('[data-field="meta"]') as HTMLElement;
      label.textContent = item.label;
      value.textContent = item.value;
      meta.textContent = item.meta;
      runtimeHost.append(runtimeFragment);
    }

    displayNameInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'displayName', value: displayNameInput.value }));
    idInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'id', value: idInput.value }));
    descriptionInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'description', value: descriptionInput.value }));
    tagsInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'tagsText', value: tagsInput.value }));
    curatedInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'curated', value: curatedInput.checked }));
    addParameterButton.addEventListener('click', () => emit(this, 'parameter-add'));
    addStageButton.addEventListener('click', () => emit(this, 'stage-add'));
    form.addEventListener('submit', (event) => {
      event.preventDefault();
      emit(this, 'save');
    });
    resetButton.addEventListener('click', () => emit(this, 'reset'));
    duplicateButton.addEventListener('click', () => emit(this, 'duplicate'));
    removeButton.addEventListener('click', () => emit(this, 'delete'));

    this.replaceChildren(fragment);
  }
}

export function defineScenesElements()
{
  if (!customElements.get('picoled-scene-list'))
  {
    customElements.define('picoled-scene-list', PicoLedSceneListElement);
  }

  if (!customElements.get('picoled-scene-editor'))
  {
    customElements.define('picoled-scene-editor', PicoLedSceneEditorElement);
  }
}

if (typeof customElements !== 'undefined')
{
  defineScenesElements();
}