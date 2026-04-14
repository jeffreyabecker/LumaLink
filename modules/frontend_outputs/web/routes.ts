import outputsSettingsIconPath from './assets/settings-outputs.svg';
import segmentsSettingsIconPath from './assets/settings-segments.svg';
import type { ModuleRouteContribution } from '@src/types/routes';

export const routes: ModuleRouteContribution = [
    {
        path: '/settings/outputs',
        component: () => import('./pages/OutputsPage.vue'),
        meta: {
            pageId: 'settings.outputs',
            navRoot: 'root.settings',
            navLabel: 'Outputs',
            navOrder: 20,
            navIconPath: outputsSettingsIconPath,
            navDescription: 'Configure output transports, hardware wiring, and per-output behavior.',
            title: 'LumaLink - Outputs',
        },
    },
    {
        path: '/settings/segments',
        component: () => import('./pages/SegmentsPage.vue'),
        meta: {
            pageId: 'settings.segments',
            navRoot: 'root.settings',
            navLabel: 'Segments',
            navOrder: 30,
            navIconPath: segmentsSettingsIconPath,
            navDescription: 'Define pixel runs and control which segments appear on the home screen.',
            title: 'LumaLink - Segments',
        },
    },
];