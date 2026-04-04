import '@shell/styles.css';
import '@modules/web_frontend/settings/outputs/page.css';
import '@modules/web_frontend/settings/outputs/components';

import { createApi } from '@shell/api/index';
import { createFrontendDataApi } from '@modules/web_frontend/frontend-api';
import { WorkflowActionKeys } from '../../workflow';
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
  state.elements.outputsList.addEventListener('output-select', (event) =>
  {
    void state.store.dispatch(WorkflowActionKeys.SELECT_ENTRY, { selectionKey: event.detail?.selectionKey });
  });

  state.elements.startCreateButton.addEventListener('click', () =>
  {
    const { capabilityCard, viewModel, workflowState } = readPageState(state);
    void state.store.dispatch(WorkflowActionKeys.START_CREATE, {
      type: capabilityCard?.type ?? viewModel.capabilityCards[0]?.type,
      seed: { title: workflowState.draft?.title || '' },
    });
  });

  state.elements.editorSurface.addEventListener('output-type-change', (event) =>
  {
    const nextType = event.detail?.type;
    if (!nextType)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.START_CREATE, {
      type: nextType,
      seed: { title: state.store.state.draft?.title || '' },
    });
  });

  state.elements.editorSurface.addEventListener('output-draft-patch', (event) => {
    void state.store.dispatch(WorkflowActionKeys.PATCH_DRAFT, event.detail ?? {});
  });

  state.elements.editorSurface.addEventListener('output-save', () => {
    void state.store.dispatch(WorkflowActionKeys.SAVE_DRAFT);
  });

  state.elements.editorSurface.addEventListener('output-reset', () => {
    void state.store.dispatch(WorkflowActionKeys.RESET_DRAFT);
  });

  state.elements.editorSurface.addEventListener('output-delete', () => {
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