import { StateManager } from './stateManager.js';
import { bindShellStoreRendering, renderShellStore } from './shellStoreDom.js';
import {
  createInitialShellStoreState,
  createShellStoreActions,
  normalizeFrameMode,
  ShellStoreRenderActions,
} from './shellStoreState.js';

export function createShellStore(context)
{
  const store = new StateManager(createInitialShellStoreState(), createShellStoreActions());

  bindShellStoreRendering(store, context, ShellStoreRenderActions, normalizeFrameMode);

  renderShellStore(context, store.state, normalizeFrameMode);
  context.shellStore = store;
  return store;
}

export function dispatchShellAction(context, actionKey, payload)
{
  return (context.shellStore ?? createShellStore(context)).dispatch(actionKey, payload);
}