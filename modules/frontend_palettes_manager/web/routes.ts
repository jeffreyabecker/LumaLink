import type { ModuleRouteContribution } from '@src/types/routes';

export const routes: ModuleRouteContribution = [
    {
        path: '/tools/palettes',
        component: () => import('./pages/PalettesPage.vue'),
        meta: {
            pageId: 'tools.palettes',
            navRoot: 'root.tools',
            navLabel: 'Palettes',
            navOrder: 30,
            navDescription: 'Manage saved stopped palettes, browse built-in palettes, and curate homepage visibility.',
            title: 'LumaLink - Palettes',
        },
    },
];
