import type { ModuleRouteContribution } from '@src/types/routes';

export const routes: ModuleRouteContribution = [
    {
        path: '/tools/render-stream',
        component: () => import('./pages/RenderStreamPage.vue'),
        meta: {
            pageId: 'tools.render-stream',
            navRoot: 'root.tools',
            navLabel: 'Render Stream',
            navOrder: 10,
            navDescription: 'Inspect live render snapshots and websocket payload timing.',
            title: 'LumaLink - Render Stream',
        },
    },
];