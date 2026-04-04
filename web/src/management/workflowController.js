import {
  WorkflowStore,
  createInitialWorkflowState,
  createWorkflowStore,
} from '../../../modules/web_frontend/web/workflow.js';

export { WorkflowStore, createInitialWorkflowState, createWorkflowStore };

export function createManagementWorkflowController(options)
{
  return createWorkflowStore(options);
}