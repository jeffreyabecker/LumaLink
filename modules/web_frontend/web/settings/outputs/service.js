import {
  readCachedOutputCapabilities,
  writeCachedOutputCapabilities,
} from '@modules/web_frontend/settings/outputs/capabilitiesCache.js';
import {
  buildOutputManagementViewModel,
  buildOutputMutationPayload,
  normalizeOutputDefinition,
} from '@modules/web_frontend/settings/outputs/model.js';

async function getOutputCapabilities(api)
{
  return api.getRenderingOutputCapabilities();
}

async function getRenderingOutputs(api)
{
  return api.getRenderingOutputs();
}

async function getSystemHardware(api)
{
  return api.getSystemHardware();
}

async function getSegmentsOverview(api)
{
  return api.getRenderingSegmentsOverview();
}

async function addRenderingOutput(api, output)
{
  return api.addRenderingOutput({ output });
}

async function removeRenderingOutput(api, outputKey)
{
  return api.removeRenderingOutput({ outputKey });
}

function buildCompanionSegmentsByOutputKey(segmentsOverviewSnapshot)
{
  const segments = Array.isArray(segmentsOverviewSnapshot?.segments) ? segmentsOverviewSnapshot.segments : [];
  const companionSegments = new Map();

  for (const entry of segments)
  {
    const definition = entry?.segment;
    const segmentKey = String(definition?.segmentKey || '').trim();
    const runs = Array.isArray(definition?.runs) ? definition.runs : [];

    if (!segmentKey || runs.length !== 1)
    {
      continue;
    }

    const run = runs[0];
  const outputKey = String(run?.outputKey || '').trim();
  const physicalStart = Number(run?.pixelStart ?? -1);
  const physicalLength = Number(run?.pixelLength ?? -1);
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
    : getOutputCapabilities(api).then((snapshot) => {
      writeCachedOutputCapabilities(snapshot);
      return snapshot;
    });

  const [outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot, segmentsOverviewSnapshot] = await Promise.all([
    getRenderingOutputs(api),
    capabilitiesPromise,
    getSystemHardware(api),
    getSegmentsOverview(api),
  ]);
  const normalizedOutputsSnapshot = {
    ...outputsSnapshot,
    outputs: Array.isArray(outputsSnapshot?.outputs)
      ? outputsSnapshot.outputs.map((output) => normalizeOutputDefinition(output)).filter(Boolean)
      : [],
  };

  const viewModel = buildOutputManagementViewModel(normalizedOutputsSnapshot, capabilitiesSnapshot, hardwareSnapshot);
  const companionSegmentsByOutputKey = buildCompanionSegmentsByOutputKey(segmentsOverviewSnapshot);
  const outputDefinitions = Array.isArray(normalizedOutputsSnapshot?.outputs) ? normalizedOutputsSnapshot.outputs : [];
  const capabilityDescriptors = Array.isArray(capabilitiesSnapshot?.capabilities) ? capabilitiesSnapshot.capabilities : [];

  return {
    outputsSnapshot: normalizedOutputsSnapshot,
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
  await addRenderingOutput(api, buildOutputMutationPayload(output));
  return output;
}

export async function removeOutputDefinition(api, outputKey)
{
  await removeRenderingOutput(api, outputKey);
}