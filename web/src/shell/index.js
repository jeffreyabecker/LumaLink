import '../styles.css';

import { bindChromeEnhancement, hydrateChrome } from './service.js';
import { enqueueNotification } from './state.js';
import { readContext } from './context.js';
import {
  bindNavigationEnhancement,
  bindPhoneDestinationEnhancement,
  bindFrameEnhancement,
  initializeNavigationState,
  setFrameMode,
} from './navigation.js';
import { createStore } from './store.js';

export { readContext } from './context.js';

export function enhance(documentRef = document)
{
  const context = readContext(documentRef);
  if (!context)
  {
    return null;
  }

  context.shellRoot.setAttribute('data-shell-enhanced', 'true');
  documentRef.documentElement.setAttribute('data-shell-template', context.shellTemplate);
  documentRef.documentElement.setAttribute('data-current-page', context.currentPage);
  createStore(context);
  initializeNavigationState(context);
  bindNavigationEnhancement(context);
  bindPhoneDestinationEnhancement(context);
  bindFrameEnhancement(context);
  bindChromeEnhancement(context, setFrameMode);
  hydrateChrome(context).catch(() => {
    enqueueNotification(context, { level: 'error', message: 'Shell hydration failed.' });
  });
  return context;
}

if (typeof document !== 'undefined')
{
  enhance(document);
}