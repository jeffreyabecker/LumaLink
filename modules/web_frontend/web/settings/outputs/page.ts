import '@shell/styles.css';
import '@modules/web_frontend/settings/outputs/page.css';

import { createApi } from '@shell/api/index';
import { createFrontendDataApi } from '@modules/web_frontend/frontend-api';
import { WorkflowActionKeys } from '../../workflow';
import { projectCapabilityFields } from '@modules/web_frontend/settings/outputs/capabilities';
import {
  createOutputManagementStore,
} from '@modules/web_frontend/settings/outputs/workflow';
import {
  getPageElements,
  getPageRoot,
  readPageState,
  renderPage,
  validatePageElements,
} from '@modules/web_frontend/settings/outputs/pageView';

function bindEvents(state)
{
  state.elements.outputsList.addEventListener('click', (event) =>
  {
    const target = event.target;
    if (!(target instanceof Element))
    {
      return;
    }

    const card = target.closest('[data-output-key]');
    if (!card)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.SELECT_ENTRY, { selectionKey: card.dataset.outputKey });
  });

  state.elements.startCreateButton.addEventListener('click', () =>
  {
    const { capabilityCard, viewModel, workflowState } = readPageState(state);
    void state.store.dispatch(WorkflowActionKeys.START_CREATE, {
      type: capabilityCard?.type ?? viewModel.capabilityCards[0]?.type,
      seed: { title: workflowState.draft?.title || '' },
    });
  });

  state.elements.typeSelect.addEventListener('change', (event) =>
  {
    const nextType = event.target.value;
    if (!nextType)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.START_CREATE, {
      type: nextType,
      seed: { title: state.store.state.draft?.title || '' },
    });
  });

  state.elements.titleInput.addEventListener('input', (event) => {
    void state.store.dispatch(WorkflowActionKeys.PATCH_DRAFT, { title: event.target.value });
  });

  state.elements.fieldGrid.addEventListener('input', (event) => {
    const input = event.target;
    if (!(input instanceof HTMLInputElement || input instanceof HTMLTextAreaElement || input instanceof HTMLSelectElement))
    {
      return;
    }

    const { capabilityCard } = readPageState(state);
    if (!capabilityCard?.capability || !input.name)
    {
      return;
    }

    const field = projectCapabilityFields(capabilityCard.capability).find((entry) => entry.key === input.name);
    if (!field)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.PATCH_DRAFT, {
      [field.key]: field.type === 'boolean' ? input.checked : input.value,
    });
  });

  state.elements.form.addEventListener('submit', (event) =>
  {
    event.preventDefault();
    void state.store.dispatch(WorkflowActionKeys.SAVE_DRAFT);
  });

  state.elements.resetButton.addEventListener('click', () =>
  {
    void state.store.dispatch(WorkflowActionKeys.RESET_DRAFT);
  });

  state.elements.removeButton.addEventListener('click', () =>
  {
    void state.store.dispatch(WorkflowActionKeys.DELETE_SELECTION);
  });
}

async function bootstrapOutputManagementPage(documentRef = document)
{
  const root = getPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  root.setAttribute('aria-busy', 'true');

  try
  {
    const rawApi = await createApi();
    const api = createFrontendDataApi(rawApi);
    const elements = getPageElements(root);
    validatePageElements(elements);
    const store = createOutputManagementStore(api);
    const state = {
      root,
      documentRef,
      elements,
      store,
    };

    store.addStartListener(() => renderPage(state));
    store.addListener(() => renderPage(state));
    bindEvents(state);
    renderPage(state);
    await store.dispatch(WorkflowActionKeys.LOAD_SNAPSHOT);
    renderPage(state);
    root.removeAttribute('aria-busy');
  }
  catch (error)
  {
    root.removeAttribute('aria-busy');
    root.innerHTML = `
      <section class="outputs-editor">
        <h1>Unable to load output-management data</h1>
        <p class="outputs-error">${error instanceof Error ? error.message : 'Unknown page bootstrap failure.'}</p>
      </section>
    `;
  }
}

void bootstrapOutputManagementPage();