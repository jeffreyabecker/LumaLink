import { StateManager } from '../stateManager.js';
import { bindRendering, render } from './storeDom.js';
import {
  createActions,
  createInitialState,
  normalizeFrameMode,
  renderActions,
} from './storeState.js';

export function createStore(context)
{
  const store = new StateManager(createInitialState(context), createActions());

  bindRendering(store, context, renderActions, normalizeFrameMode);

  render(context, store.state, normalizeFrameMode);
  context.store = store;
  return store;
}

export function dispatchAction(context, actionKey, payload)
{
  return (context.store ?? createStore(context)).dispatch(actionKey, payload);
}