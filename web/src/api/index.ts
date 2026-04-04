import { GeneratedApiClient } from './generated-client';

export class ApiClient extends GeneratedApiClient
{
}

export async function createApi(options: ConstructorParameters<typeof ApiClient>[0] = {})
{
  return new ApiClient(options);
}
