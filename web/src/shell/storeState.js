import { createState } from './state.js';

export function normalizeFrameMode(mode)
{
  return ['closed', 'nav', 'brightness', 'status'].includes(mode) ? mode : 'closed';
}

function patchState(state, patch)
{
  return { ...state, ...(patch ?? {}) };
}

export function createInitialState(context = {})
{
  return {
    ...createState(),
    frameMode: 'closed',
    navPendingPageId: '',
    breakpoint: 'desktop',
    shellArea: context.shellArea ?? 'unknown',
    phoneNavPlacement: context.phoneNavPlacement ?? 'none',
    statusDensity: 'full',
  };
}

export function createActions()
{
  return {
    applyChromeState(state, patch)
    {
      return patchState(state, patch ?? {});
    },
    enqueueNotification(state, notification)
    {
      const notifications = [...(state.notifications ?? []), notification].slice(-4);
      return patchState(state, { notifications });
    },
    setFrameMode(state, frameMode)
    {
      return patchState(state, { frameMode: normalizeFrameMode(frameMode) });
    },
    setNavigationPending(state, nextPageId)
    {
      return patchState(state, { navPendingPageId: nextPageId ?? '' });
    },
    clearNavigationPending(state)
    {
      return patchState(state, { navPendingPageId: '' });
    },
    syncResponsiveState(state, nextState)
    {
      const nextFrameMode = nextState?.frameMode ?? state.frameMode;
      return patchState(state, {
        breakpoint: nextState?.breakpoint ?? state.breakpoint,
        shellArea: nextState?.shellArea ?? state.shellArea,
        phoneNavPlacement: nextState?.phoneNavPlacement ?? state.phoneNavPlacement,
        statusDensity: nextState?.statusDensity ?? state.statusDensity,
        frameMode: normalizeFrameMode(nextFrameMode),
      });
    },
  };
}

export const renderActions = Object.freeze([
  'applyChromeState',
  'enqueueNotification',
  'setFrameMode',
  'setNavigationPending',
  'clearNavigationPending',
  'syncResponsiveState',
]);