import { createApi } from '../api/index.js';

export class ShellChromeApi
{
  constructor(apiClient)
  {
    this.apiClient = apiClient;
  }

  static async create(options = {})
  {
    return new ShellChromeApi(await createApi(options));
  }

  getRuntimeStatus()
  {
    return this.apiClient.getSystemRuntimeStatus();
  }

  getGlobalLight()
  {
    return this.apiClient.getSystemGlobalLight();
  }

  setGlobalPower(nextPower)
  {
    return this.apiClient.setSystemGlobalLightPower({ state: nextPower });
  }

  setGlobalBrightness(brightness)
  {
    return this.apiClient.setSystemGlobalBrightness({ brightness });
  }
}