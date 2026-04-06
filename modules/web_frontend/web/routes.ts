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
];