import { buildOutputMutationPayload } from '@modules/web_frontend/settings/outputs/drafts';

export async function saveOutputDefinition(api, output)
{
  await api.addRenderingOutput(buildOutputMutationPayload(output));
  return output;
}

export async function removeOutputDefinition(api, outputKey)
{
  await api.removeRenderingOutput(outputKey);
}