import type { RouteRecordRaw } from 'vue-router';

export interface RouteContributionMeta
{
    pageId: string;
    navRoot: string;
    navLabel: string;
    navOrder: number;
    title: string;
}

export type RouteContribution = RouteRecordRaw & {
    meta: RouteContributionMeta;
};

export type ModuleRouteContribution = ReadonlyArray<RouteContribution>;