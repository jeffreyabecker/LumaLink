import type { ModuleRouteContribution } from '@src/types/routes';

export const routes: ModuleRouteContribution = [
    {
        path: '/tools/render-stream',
        component: () => import('./pages/RenderStreamPage.vue'),
        meta: {
            pageId: 'tools.renderStream',
            navRoot: 'root.tools',
            navLabel: 'Render Stream',
            navOrder: 20,
            navDescription: 'Live preview of rendered segment output streamed over WebSocket.',
            title: 'LumaLink - Render Stream',
        },
    },
];
