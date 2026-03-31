export const shellRootDefinitions = Object.freeze([
  {
    id: 'root.home',
    destinationId: 'home',
    label: 'Home',
    order: 10,
    shellArea: 'primary'
  },
  {
    id: 'root.effects',
    destinationId: 'effects',
    label: 'Effects',
    order: 20,
    shellArea: 'primary'
  },
  {
    id: 'root.palettes',
    destinationId: 'palettes',
    label: 'Palettes',
    order: 30,
    shellArea: 'primary'
  },
  {
    id: 'root.segments',
    destinationId: 'segments',
    label: 'Segments',
    order: 40,
    shellArea: 'primary'
  },
  {
    id: 'root.library',
    destinationId: 'library',
    label: 'Library',
    order: 50,
    shellArea: 'primary'
  },
  {
    id: 'root.settings',
    destinationId: 'settings',
    label: 'Settings',
    order: 60,
    shellArea: 'settings'
  },
  {
    id: 'root.tools',
    destinationId: 'tools',
    label: 'Tools',
    order: 70,
    shellArea: 'primary'
  }
]);

export function buildShellRootLookup(roots = shellRootDefinitions)
{
  return new Map((roots ?? []).map((root) => [root.id, root]));
}

export function resolveShellRoot(navRoot, rootLookup = buildShellRootLookup())
{
  return rootLookup.get(navRoot) ?? null;
}

export function resolveShellRootLabel(navRoot, rootLookup = buildShellRootLookup())
{
  return resolveShellRoot(navRoot, rootLookup)?.label ?? null;
}

export function resolveShellArea(navRoot, rootLookup = buildShellRootLookup())
{
  return resolveShellRoot(navRoot, rootLookup)?.shellArea ?? 'unknown';
}