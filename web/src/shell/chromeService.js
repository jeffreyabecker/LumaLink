import { createChromeSnapshot } from './chromeSnapshot.js';

function createFallbackGlobalLight(state)
{
  return {
    power: state?.power,
    brightness: state?.brightness ?? 0,
    brightnessRange: {
      min: state?.brightnessMin ?? 0,
      max: state?.brightnessMax ?? 255,
    },
  };
}

export class ShellChromeService
{
  constructor({ api, cache } = {})
  {
    this.api = api;
    this.cache = cache;
  }

  async readChromeSnapshot(state)
  {
    const cachedGlobalLight = this.cache?.readGlobalLight() ?? null;
    const [runtimeResult, globalLightResult] = await Promise.allSettled([
      this.api.getRuntimeStatus(),
      this.api.getGlobalLight(),
    ]);

    const liveGlobalLight = globalLightResult.status === 'fulfilled' ? globalLightResult.value : null;
    const effectiveGlobalLight = liveGlobalLight ?? cachedGlobalLight ?? createFallbackGlobalLight(state);

    if (liveGlobalLight)
    {
      this.cache?.writeGlobalLight(liveGlobalLight);
    }

    return createChromeSnapshot({
      runtimeStatus: runtimeResult.status === 'fulfilled' ? runtimeResult.value : null,
      runtimeError: runtimeResult.status === 'rejected' ? runtimeResult.reason : null,
      globalLight: effectiveGlobalLight,
      globalLightError: globalLightResult.status === 'rejected' ? globalLightResult.reason : null,
    });
  }

  async setGlobalPower(nextPower, state)
  {
    await this.api.setGlobalPower(nextPower);
    return this.readChromeSnapshot(state);
  }

  async setGlobalBrightness(brightness, state)
  {
    await this.api.setGlobalBrightness(brightness);
    return this.readChromeSnapshot(state);
  }
}