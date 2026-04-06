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
            title: 'PicoLED - Outputs',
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
            title: 'PicoLED - Segments',
        },
    },
];