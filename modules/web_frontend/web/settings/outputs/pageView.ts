import { createEmptyOutputManagementViewModel } from '@modules/web_frontend/settings/outputs/viewModel';
function qs(root, selector)
{
  return root.querySelector(selector);
}

function renderHero(state, pageState)
{
  const { workflowState, viewModel } = pageState;
  state.elements.configuredCount.textContent = String(viewModel.configuredCount ?? 0);
  state.elements.supportedCount.textContent = String(viewModel.supportedCount ?? 0);
  state.elements.readyCount.textContent = String((viewModel.capabilityCards ?? []).filter((card) => card?.availability?.status === 'available').length);
  state.elements.notice.hidden = !workflowState.notice;
  state.elements.notice.textContent = workflowState.notice || '';
  state.elements.error.hidden = !workflowState.error;
  state.elements.error.textContent = workflowState.error || '';
}

export function getPageRoot(documentRef = document)
{
  return documentRef.querySelector('[data-shell-slot="page"]');
}

export function getPageElements(root)
{
  return {
    page: qs(root, '[data-outputs-page]'),
    configuredCount: qs(root, '[data-summary="configured"]'),
    supportedCount: qs(root, '[data-summary="supported"]'),
    readyCount: qs(root, '[data-summary="ready"]'),
    notice: qs(root, '[data-banner="notice"]'),
    error: qs(root, '[data-banner="error"]'),
    outputsList: qs(root, '[data-region="outputs-list"]'),
    startCreateButton: qs(root, '[data-action="start-create"]'),
    editorSurface: qs(root, '[data-region="editor-surface"]'),
  };
}

export function validatePageElements(elements)
{
  const requiredEntries = [
    ['page', elements.page],
    ['configuredCount', elements.configuredCount],
    ['supportedCount', elements.supportedCount],
    ['readyCount', elements.readyCount],
    ['outputsList', elements.outputsList],
    ['startCreateButton', elements.startCreateButton],
    ['editorSurface', elements.editorSurface],
  ];

  for (const [key, value] of requiredEntries)
  {
    if (!value)
    {
      throw new Error(`Output management page is missing required element '${key}'.`);
    }
  }
}

export function readPageState(state)
{
  const workflowState = state.store.state;
  const viewModel = workflowState.viewModel ?? createEmptyOutputManagementViewModel();
  const outputs = Array.isArray(workflowState.snapshot?.viewModel?.outputs)
    ? workflowState.snapshot.viewModel.outputs
    : Array.isArray(workflowState.snapshot?.outputs)
      ? workflowState.snapshot.outputs
      : [];
  const selectionKey = String(workflowState.selectionKey || '').trim();
  const selectedOutput = selectionKey
    ? outputs.find((entry) => entry?.key === selectionKey) ?? null
    : null;
  const capabilityCards = Array.isArray(workflowState.snapshot?.viewModel?.capabilityCards)
    ? workflowState.snapshot.viewModel.capabilityCards
    : [];

  let capabilityCard = null;
  if (selectedOutput?.capability)
  {
    capabilityCard = capabilityCards.find((card) => card?.type === selectedOutput.capability.type) ?? null;
  }

  if (!capabilityCard)
  {
    const preferredType = String(workflowState.draft?.type || '').trim();
    capabilityCard = capabilityCards.find((card) => card?.type === preferredType)
      ?? capabilityCards.find((card) => card?.availability?.status !== 'unsupported')
      ?? capabilityCards[0]
      ?? null;
  }

  return {
    workflowState,
    viewModel,
    selectedOutput,
    capabilityCard,
  };
}

export function renderPage(state)
{
  const pageState = readPageState(state);
  state.elements.page.hidden = false;
  state.root.setAttribute('aria-busy', state.store.status === 'processing' ? 'true' : 'false');
  renderHero(state, pageState);
  state.elements.outputsList.setState({
    outputs: pageState.viewModel.outputs,
    selectionKey: pageState.workflowState.selectionKey,
  });
  state.elements.startCreateButton.disabled = pageState.viewModel.capabilityCards.length === 0;
  state.elements.editorSurface.setState(pageState);
}