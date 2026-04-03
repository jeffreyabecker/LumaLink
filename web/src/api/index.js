import { GeneratedApiClient } from './generated-client.js';

export class ApiClient extends GeneratedApiClient
{
}

export async function createApi(options = {})
{
  return new ApiClient(options);
}
