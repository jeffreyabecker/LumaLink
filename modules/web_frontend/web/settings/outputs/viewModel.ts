import {
  classifyCapabilityAvailability,
  findCapabilityForOutput,
  getCapabilityTitle,
  getVisibleCapabilityFields,
} from '@modules/web_frontend/settings/outputs/capabilities';
import { normalizeOutputDefinition } from '@modules/web_frontend/settings/outputs/drafts';

export function createEmptyOutputManagementViewModel()
{
  return {
    stateVersion: 0,
    capabilityVersion: 0,
    hardwareStateVersion: 0,
    outputs: [],
    capabilityCards: [],
    supportedCount: 0,
    configuredCount: 0,
  };
}

function describeConfiguredOutput(output, capability, availability)
{
  const key = output?.id || 'unnamed-output';
  const title = String(output?.title || key);
  const type = capability?.type || output?.type || 'unknown';
  const enabled = output?.en === false ? 'Disabled' : 'Enabled';
  const capabilityTitle = getCapabilityTitle(capability ?? { type });

  return {
    key,
    title,
    capabilityTitle,
    type,
    enabled,
    availability,
    output,
    capability,
    summary: `${capabilityTitle} · ${enabled} · ${key}`,
  };
}

export function buildOutputManagementViewModel(outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot)
{
  const capabilities = Array.isArray(capabilitiesSnapshot?.capabilities) ? capabilitiesSnapshot.capabilities : [];
  const configuredOutputs = Array.isArray(outputsSnapshot?.outputs)
    ? outputsSnapshot.outputs.map((output) => normalizeOutputDefinition(output)).filter(Boolean)
    : [];

  const capabilityCards = capabilities.map((capability) => ({
    type: capability.type,
    title: getCapabilityTitle(capability),
    description: capability.description || 'No descriptor summary available.',
    availability: classifyCapabilityAvailability(capability, hardwareSnapshot),
    fields: getVisibleCapabilityFields(capability),
    capability,
  }));

  const outputs = configuredOutputs.map((output) => {
    const capability = findCapabilityForOutput(output, capabilities);
    const availability = capability
      ? classifyCapabilityAvailability(capability, hardwareSnapshot)
      : {
          status: 'unknown',
          tone: 'warning',
          label: 'Descriptor unavailable',
          detail: 'The configured output no longer matches any registered output descriptor.',
          resourceHints: [],
        };

    return describeConfiguredOutput(output, capability, availability);
  });

  return {
    stateVersion: outputsSnapshot?.stateVersion ?? 0,
    capabilityVersion: capabilitiesSnapshot?.capabilityVersion ?? 0,
    hardwareStateVersion: hardwareSnapshot?.stateVersion ?? 0,
    outputs,
    capabilityCards,
    supportedCount: capabilityCards.length,
    configuredCount: outputs.length,
  };
}