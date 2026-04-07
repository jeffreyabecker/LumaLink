import { createMemoryHistory, createRouter, createWebHistory, type RouteRecordRaw } from 'vue-router';

import { routes as paletteManagementRoutes } from '../../../modules/palette_management/web/routes';
import { routes as sceneManagementRoutes } from '../../../modules/scene_management/web/routes';
import { routes as renderStreamRoutes } from '../../../modules/render_stream/web/routes';
import { routes as webFrontendRoutes } from '../../../modules/web_frontend/web/routes';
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
    ...paletteManagementRoutes,
    ...sceneManagementRoutes,
    ...renderStreamRoutes,
    ...webFrontendRoutes,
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