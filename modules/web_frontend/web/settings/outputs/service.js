import {
  readCachedOutputCapabilities,
  writeCachedOutputCapabilities,
} from '@modules/web_frontend/settings/outputs/capabilitiesCache.js';
import { buildOutputManagementViewModel } from '@modules/web_frontend/settings/outputs/model.js';

function buildCompanionSegmentsByOutputKey(segmentsOverviewSnapshot)
{
  const segments = Array.isArray(segmentsOverviewSnapshot?.segments) ? segmentsOverviewSnapshot.segments : [];
  const companionSegments = new Map();

  for (const entry of segments)
  {
    const definition = entry?.segment;
    const segmentKey = String(definition?.id || '').trim();
    const runs = Array.isArray(definition?.runs) ? definition.runs : [];

    if (!segmentKey || runs.length !== 1)
    {
      continue;
    }

    const run = runs[0];
    const outputKey = String(run?.out || '').trim();
    const physicalStart = Number(run?.ps ?? -1);
    const physicalLength = Number(run?.pl ?? -1);
    if (!outputKey || physicalStart !== 0 || physicalLength < 0)
    {
      continue;
    }

    companionSegments.set(outputKey, {
      segmentKey,
      active: Boolean(entry?.active),
      activeState: entry?.activeState || null,
      isOutputBackedCandidate: segmentKey === outputKey,
    });
  }

  return companionSegments;
}

export async function loadOutputManagementSnapshot(api)
{
  const cachedCapabilitiesSnapshot = readCachedOutputCapabilities();
  const capabilitiesPromise = cachedCapabilitiesSnapshot
    ? Promise.resolve(cachedCapabilitiesSnapshot)
    : api.rendering.outputCapabilities.get().then((snapshot) => {
      writeCachedOutputCapabilities(snapshot);
      return snapshot;
    });

  const [outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot, segmentsOverviewSnapshot] = await Promise.all([
    api.rendering.outputs.get(),
    capabilitiesPromise,
    api.system.hardware.get(),
    api.rendering.segments.overview.get(),
  ]);

  const viewModel = buildOutputManagementViewModel(outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot);
  const companionSegmentsByOutputKey = buildCompanionSegmentsByOutputKey(segmentsOverviewSnapshot);
  const outputDefinitions = Array.isArray(outputsSnapshot?.outputs) ? outputsSnapshot.outputs : [];
  const capabilityDescriptors = Array.isArray(capabilitiesSnapshot?.capabilities) ? capabilitiesSnapshot.capabilities : [];

  return {
    outputsSnapshot,
    capabilitiesSnapshot,
    hardwareSnapshot,
    segmentsOverviewSnapshot,
    outputDefinitions,
    capabilityDescriptors,
    companionSegmentsByOutputKey,
    viewModel,
  };
}

export async function saveOutputDefinition(api, output)
{
  await api.rendering.output.add({ output });
  return output;
}

export async function removeOutputDefinition(api, outputKey)
{
  await api.rendering.output.remove({ outputKey });
}