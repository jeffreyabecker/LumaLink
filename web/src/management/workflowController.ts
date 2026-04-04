import {
  WorkflowStore,
  createInitialWorkflowState,
  createWorkflowStore,
} from '../../../modules/web_frontend/web/workflow';

export { WorkflowStore, createInitialWorkflowState, createWorkflowStore };

export function createManagementWorkflowController(options)
{
  return createWorkflowStore(options);
}