import { StateManager } from '../stateManager.js';
import { bindShellView } from './view.js';
import {
  createInitialState,
  normalizeFrameMode,
  renderActionKeys,
} from './storeModel.js';
import { createShellStoreActions } from './storeActions.js';

export function createShellStore(app)
{
  const store = new StateManager(createInitialState(app), createShellStoreActions(app));

  bindShellView(store, app, renderActionKeys, normalizeFrameMode);
  app.store = store;
  store.dispatch('bootstrap');
  return store;
}