export async function hydrateChrome(context)
{
  try
  {
    return await context.store.dispatch('hydrateChrome');
  }
  catch
  {
    return context.store.dispatch('hydrationFailed');
  }
}

export function bindChromeEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-chrome-bound', 'true');

  const controlHandlers = {
    onPowerToggle: async () => {
      await context.store.dispatch('toggleGlobalPower');
    },
    onBrightnessCommit: async (brightness, max) => {
      await context.store.dispatch('commitBrightness', { brightness, max });
    },
  };

  context.globalLightControls?.bindHandlers(controlHandlers);
  context.compactDock?.bindGlobalLightHandlers(controlHandlers);
}