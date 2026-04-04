import type { FrontendDataApi } from '@modules/web_frontend/frontend-api';
import type {
  HardwareSnapshotResponse,
  OutputCapabilitiesResponse,
  OutputDefinition,
  OutputsResponse,
  SegmentsOverviewResponse,
} from '@shell/api/generated-client';

export interface OutputCapabilityResourceHint
{
  resourceType: string;
  totalCount: number;
  allocatedCount: number;
  availableCount: number;
  individuallyAddressable: boolean;
}

export interface OutputCapabilityAvailability
{
  status: string;
  tone: string;
  label: string;
  detail: string;
  resourceHints: OutputCapabilityResourceHint[];
}

export interface OutputCapabilityField
{
  key: string;
  label: string;
  type: string;
  required: boolean;
  description: string;
  enumValues: unknown[];
  constValue?: unknown;
  minimum?: number;
  maximum?: number;
  schema?: unknown;
}

export interface OutputCapabilityCard
{
  type: string;
  title: string;
  description: string;
  availability: OutputCapabilityAvailability;
  fields: OutputCapabilityField[];
  capability: any;
}

export interface ConfiguredOutputEntry
{
  key: string;
  title: string;
  capabilityTitle: string;
  type: string;
  enabled: string;
  availability: OutputCapabilityAvailability;
  output: any;
  capability: any;
  summary: string;
}

export interface OutputManagementViewModel
{
  stateVersion: number;
  capabilityVersion: number;
  hardwareStateVersion: number;
  outputs: ConfiguredOutputEntry[];
  capabilityCards: OutputCapabilityCard[];
  supportedCount: number;
  configuredCount: number;
}

export interface OutputManagementSnapshot
{
  outputsSnapshot: OutputsResponse;
  capabilitiesSnapshot: OutputCapabilitiesResponse;
  hardwareSnapshot: HardwareSnapshotResponse;
  segmentsOverviewSnapshot: SegmentsOverviewResponse;
  outputDefinitions: OutputDefinition[];
  capabilityDescriptors: any[];
  companionSegmentsByOutputKey: Map<string, any>;
  viewModel: OutputManagementViewModel;
}

export type OutputManagementFrontendApi = Pick<
  FrontendDataApi,
  | 'getRenderingOutputs'
  | 'getRenderingOutputCapabilities'
  | 'getSystemHardware'
  | 'getRenderingSegmentsOverview'
  | 'addRenderingOutput'
  | 'removeRenderingOutput'
>;