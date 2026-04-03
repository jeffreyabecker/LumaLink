import '../styles.css';

import { bindChromeEnhancement, hydrateChrome } from './service.js';
import { readContext } from './context.js';
import {
  bindNavigationEnhancement,
  bindPhoneDestinationEnhancement,
  bindFrameEnhancement,
  initializeNavigationState,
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

  createStore(context);
  initializeNavigationState(context);
  bindNavigationEnhancement(context);
  bindPhoneDestinationEnhancement(context);
  bindFrameEnhancement(context);
  bindChromeEnhancement(context);
  hydrateChrome(context);
  return context;
}

if (typeof document !== 'undefined')
{
  enhance(document);
}