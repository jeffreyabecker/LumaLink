import { StateManager } from '../stateManager';
import { bindShellView } from './view';
import {
  createInitialState,
  normalizeFrameMode,
  renderActionKeys,
} from './storeModel';
import { createShellStoreActions } from './storeActions';

export function createShellStore(app)
{
  const store = new StateManager(createInitialState(app), createShellStoreActions(app));

  bindShellView(store, app, renderActionKeys, normalizeFrameMode);
  app.store = store;
  store.dispatch('bootstrap');
  return store;
}