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
  const store = new StateManager(createInitialState(context), createActions(context));

  bindRendering(store, context, renderActions, normalizeFrameMode);
  context.store = store;
  store.dispatch('bootstrap');
  return store;
}

export function dispatchAction(context, actionKey, payload)
{
  return (context.store ?? createStore(context)).dispatch(actionKey, payload);
}