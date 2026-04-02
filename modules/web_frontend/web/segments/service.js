import { buildSegmentsManagementViewModel } from '@modules/web_frontend/segments/model.js';

function isSegmentStateNotFoundError(error)
{
  return error?.status === 404 || error?.code === 'RENDERING_SEGMENT_STATE_NOT_FOUND';
}

function normalizeSegmentDefinitions(overviewSnapshot)
{
  const overviewEntries = Array.isArray(overviewSnapshot?.segments) ? overviewSnapshot.segments : [];
  return overviewEntries
    .map((entry) => entry?.segment)
    .filter((segment) => segment && typeof segment === 'object');
}

function normalizeCommittedRenderStates(segmentStatesSnapshot)
{
  return Array.isArray(segmentStatesSnapshot?.segments)
    ? segmentStatesSnapshot.segments.filter((segment) => segment && typeof segment === 'object')
    : [];
}

export function projectSegmentManagementViewModel(snapshot, pendingActivations = new Map())
{
  return buildSegmentsManagementViewModel(
    snapshot?.overviewSnapshot,
    snapshot?.outputsSnapshot,
    pendingActivations
  );
}

export async function loadSegmentManagementSnapshot(api, pendingActivations = new Map())
{
  const [overviewSnapshot, outputsSnapshot, segmentStatesSnapshot] = await Promise.all([
    api.rendering.segments.overview.get(),
    api.rendering.outputs.get(),
    api.rendering.segmentStates.get(),
  ]);

  return {
    overviewSnapshot,
    outputsSnapshot,
    segmentStatesSnapshot,
    segmentDefinitions: normalizeSegmentDefinitions(overviewSnapshot),
    committedRenderStates: normalizeCommittedRenderStates(segmentStatesSnapshot),
    viewModel: projectSegmentManagementViewModel({ overviewSnapshot, outputsSnapshot, segmentStatesSnapshot }, pendingActivations),
  };
}

export async function saveSegmentDefinition(api, payload)
{
  await api.rendering.segmentDefinition.add(payload);
  return payload;
}

export async function removeSegmentDefinition(api, segmentKey)
{
  await api.rendering.segmentDefinition.remove({ segmentKey });
}

export async function stageSegmentActivation(api, segmentKey, active)
{
  if (active)
  {
    await api.rendering.segmentState.upsert({ segmentKey });
    return;
  }

  try
  {
    await api.rendering.segmentState.remove({ segmentKey });
  }
  catch (error)
  {
    if (isSegmentStateNotFoundError(error))
    {
      return;
    }

    throw error;
  }
}

export async function setSegmentActive(api, segmentKey, active)
{
  await stageSegmentActivation(api, segmentKey, active);

  try
  {
    await api.rendering.apply({});
  }
  catch (error)
  {
    try
    {
      await api.rendering.discard({});
    }
    catch
    {
      // Ignore discard follow-up failures and surface the original apply error.
    }

    throw error;
  }
}

export async function commitSegmentActivationDraft(api, discardOnly = false)
{
  if (discardOnly)
  {
    await api.rendering.discard({});
    return;
  }

  await api.rendering.apply({});
}