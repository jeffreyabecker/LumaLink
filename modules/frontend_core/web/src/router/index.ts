import { createMemoryHistory, createRouter, createWebHistory, type RouteRecordRaw } from 'vue-router';

import { routes as renderStreamRoutes } from '@modules/frontend_render_stream/routes';
import { routes as frontendOutputsRoutes } from '@modules/frontend_outputs/routes';
import { routes as palettesRoutes } from '@modules/frontend_palettes_manager/routes';
import { routes as scenesRoutes } from '@modules/frontend_scenes_manager/routes';
import HomePage from '@src/pages/HomePage.vue';
import SettingsOverview from '@shell/pages/SettingsOverview.vue';
import ToolsOverview from '@shell/pages/ToolsOverview.vue';

const routes: RouteRecordRaw[] = [
    {
        path: '/',
        component: HomePage,
        meta: {
            pageId: 'home',
            navRoot: 'root.home',
            navLabel: 'Home',
            navOrder: 10,
            title: 'LumaLink',
        },
    },
    {
        path: '/settings',
        component: SettingsOverview,
        meta: {
            pageId: 'settings',
            navRoot: 'root.settings',
            navLabel: 'Settings',
            navOrder: 10,
            title: 'LumaLink - Settings',
        },
    },
    {
        path: '/tools',
        component: ToolsOverview,
        meta: {
            pageId: 'tools',
            navRoot: 'root.tools',
            navLabel: 'Tools',
            navOrder: 10,
            title: 'LumaLink - Tools',
        },
    },
    ...renderStreamRoutes,
    ...frontendOutputsRoutes,
    ...palettesRoutes,
    ...scenesRoutes,
];

function createHistory()
{
    if (typeof window === 'undefined' || typeof window.location === 'undefined')
    {
        return createMemoryHistory();
    }

    return createWebHistory();
}

export const router = createRouter({
    history: createHistory(),
    routes,
});

router.afterEach((to) => {
    if (typeof document === 'undefined')
    {
        return;
    }

    const title = typeof to.meta.title === 'string' ? to.meta.title : 'LumaLink';
    document.title = title;
});