import type { ModuleRouteContribution } from '@src/types/routes';

export const routes: ModuleRouteContribution = [
    {
        path: '/tools/scenes',
        component: () => import('./pages/ScenesPage.vue'),
        meta: {
            pageId: 'tools.scenes',
            navRoot: 'root.tools',
            navLabel: 'Scenes',
            navOrder: 20,
            navDescription: 'Manage scene definitions, abstract parameters, and homepage curation order.',
            title: 'LumaLink - Scenes',
        },
    },
];
