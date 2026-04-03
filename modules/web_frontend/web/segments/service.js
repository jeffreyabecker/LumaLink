import { buildSegmentsManagementViewModel } from '@modules/web_frontend/segments/model.js';

async function getSegmentsOverview(api)
{
  return api.getRenderingSegmentsOverview();
}

async function getRenderingOutputs(api)
{
  return api.getRenderingOutputs();
}

async function getSegmentStates(api)
{
  return api.getRenderingSegmentStates();
}

async function addSegmentDefinition(api, payload)
{
  return api.addRenderingSegmentDefinition(payload);
}

async function deleteSegmentDefinition(api, segmentKey)
{
  return api.removeRenderingSegmentDefinition({ segmentKey });
}

async function upsertSegmentState(api, segmentKey)
{
  return api.upsertRenderingSegmentState({ segmentKey });
}

async function removeSegmentState(api, segmentKey)
{
  return api.removeRenderingSegmentState({ segmentKey });
}

async function applyRenderingDraft(api)
{
  return api.applyRenderingDraft({});
}

async function discardRenderingDraft(api)
{
  return api.discardRenderingDraft({});
}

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
    getSegmentsOverview(api),
    getRenderingOutputs(api),
    getSegmentStates(api),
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
  await addSegmentDefinition(api, payload);
  return payload;
}

export async function removeSegmentDefinition(api, segmentKey)
{
  await deleteSegmentDefinition(api, segmentKey);
}

export async function stageSegmentActivation(api, segmentKey, active)
{
  if (active)
  {
    await upsertSegmentState(api, segmentKey);
    return;
  }

  try
  {
    await removeSegmentState(api, segmentKey);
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
    await applyRenderingDraft(api);
  }
  catch (error)
  {
    try
    {
      await discardRenderingDraft(api);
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
    await discardRenderingDraft(api);
    return;
  }

  await applyRenderingDraft(api);
}