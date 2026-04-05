import navigationManifest from '../../build-generated/navigation.generated.json';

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
    sourceModule: string;
    sourcePath: string;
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