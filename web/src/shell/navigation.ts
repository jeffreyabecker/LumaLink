import navigationManifest from '../../build-generated/navigation.generated.json';
import type { RouteRecordNormalized } from 'vue-router';

export interface ShellNavigationRoot
{
    id: string;
    destinationId: string;
    label: string;
    order: number;
    shellArea: string;
    phoneNav: string;
}

export interface ShellNavigationEntry
{
    id: string;
    label: string;
    parentId: string;
    order: number;
    iconPath?: string;
    description?: string;
    sourceModule: string;
    sourcePath: string;
    path?: string;
}

interface RouteNavigationMeta
{
    pageId?: unknown;
    navRoot?: unknown;
    navLabel?: unknown;
    navOrder?: unknown;
    navIconPath?: unknown;
    navDescription?: unknown;
}

export interface PageIdentity
{
    currentPage: string;
    navRoot: string;
}

export const roots = Object.freeze((navigationManifest.roots ?? []) as Array<ShellNavigationRoot>);
export const entries = Object.freeze((navigationManifest.entries ?? []) as Array<ShellNavigationEntry>);

const entriesByRoot = new Map<string, Array<ShellNavigationEntry>>();
for (const entry of entries)
{
    const existingEntries = entriesByRoot.get(entry.parentId) ?? [];
    existingEntries.push(entry);
    existingEntries.sort((left, right) => left.order - right.order || left.id.localeCompare(right.id));
    entriesByRoot.set(entry.parentId, existingEntries);
}

function readMetaContent(name: string, documentRef: Document | null)
{
    return documentRef?.querySelector(`meta[name="${name}"]`)?.getAttribute('content')?.trim() ?? '';
}

export function getEntriesForRoot(rootId: string)
{
    return entriesByRoot.get(rootId) ?? [];
}

export function getRootById(rootId: string)
{
    return roots.find((root) => root.id === rootId) ?? null;
}

export function getEntryById(entryId: string)
{
    return entries.find((entry) => entry.id === entryId) ?? null;
}

export function getEntryHref(entry: ShellNavigationEntry)
{
    if (typeof entry.path === 'string' && entry.path.length > 0)
    {
        return entry.path;
    }

    const normalizedSourcePath = entry.sourcePath.replace(/\\/g, '/');
    const webRootMarker = '/web/';
    const markerIndex = normalizedSourcePath.indexOf(webRootMarker);
    const relativePath = markerIndex >= 0
        ? normalizedSourcePath.slice(markerIndex + webRootMarker.length)
        : normalizedSourcePath;

    if (relativePath === 'index.html')
    {
        return '/';
    }

    if (relativePath.endsWith('/index.html'))
    {
        return `/${relativePath.slice(0, -'index.html'.length)}`;
    }

    return `/${relativePath}`;
}

export function getRootHref(root: ShellNavigationRoot)
{
    if (root.destinationId === 'home')
    {
        return '/';
    }

    return `/${root.destinationId}/`;
}

export function getCurrentPageIdentity(documentRef: Document | null = typeof document === 'undefined' ? null : document): PageIdentity
{
    return {
        currentPage: readMetaContent('picoled:current-page', documentRef),
        navRoot: readMetaContent('picoled:nav-root', documentRef),
    };
}

export function createRouteNavigationEntries(routes: ReadonlyArray<RouteRecordNormalized>)
{
    const routeEntries = routes
        .map((route) => {
            const meta = (route.meta ?? {}) as RouteNavigationMeta;
            const pageId = typeof meta.pageId === 'string' ? meta.pageId : '';
            const navRoot = typeof meta.navRoot === 'string' ? meta.navRoot : '';
            const navLabel = typeof meta.navLabel === 'string' ? meta.navLabel : '';
            const navOrder = typeof meta.navOrder === 'number' ? meta.navOrder : Number(meta.navOrder ?? Number.NaN);
            const navIconPath = typeof meta.navIconPath === 'string' ? meta.navIconPath : undefined;
            const navDescription = typeof meta.navDescription === 'string' ? meta.navDescription : undefined;

            if (!pageId || !navRoot || !navLabel || Number.isNaN(navOrder))
            {
                return null;
            }

            return {
                id: pageId,
                label: navLabel,
                parentId: navRoot,
                order: navOrder,
                iconPath: navIconPath,
                description: navDescription,
                sourceModule: 'router',
                sourcePath: route.path,
                path: route.path,
            } satisfies ShellNavigationEntry;
        });

    return routeEntries
        .filter((entry): entry is NonNullable<typeof entry> => entry !== null)
        .sort((left, right) => left.order - right.order || left.id.localeCompare(right.id));
}

export function createShellNavigationEntries(routes: ReadonlyArray<RouteRecordNormalized>)
{
    const mergedEntries = new Map<string, ShellNavigationEntry>();

    for (const entry of entries)
    {
        mergedEntries.set(entry.id, entry);
    }

    for (const entry of createRouteNavigationEntries(routes))
    {
        mergedEntries.set(entry.id, entry);
    }

    return [...mergedEntries.values()]
        .sort((left, right) => left.parentId.localeCompare(right.parentId) || left.order - right.order || left.id.localeCompare(right.id));
}