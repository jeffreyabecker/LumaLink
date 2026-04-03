export const rootDefinitions = Object.freeze([
  {
    id: 'root.home',
    destinationId: 'home',
    label: 'Home',
    order: 10,
    shellArea: 'primary',
    phoneNav: 'bottom'
  },
  {
    id: 'root.settings',
    destinationId: 'settings',
    label: 'Settings',
    order: 20,
    shellArea: 'settings',
    phoneNav: 'more'
  },
  {
    id: 'root.tools',
    destinationId: 'tools',
    label: 'Tools',
    order: 30,
    shellArea: 'primary',
    phoneNav: 'more'
  }
]);

const rootLookup = new Map(rootDefinitions.map((root) => [root.id, root]));

export function buildLookup(roots = rootDefinitions)
{
  if (roots === rootDefinitions)
  {
    return rootLookup;
  }

  return new Map((roots ?? []).map((root) => [root.id, root]));
}

function resolveRoot(navRoot, lookup = buildLookup())
{
  return lookup.get(navRoot) ?? null;
}

export function resolveLabel(navRoot, lookup = buildLookup())
{
  return resolveRoot(navRoot, lookup)?.label ?? null;
}

export function resolveArea(navRoot, lookup = buildLookup())
{
  return resolveRoot(navRoot, lookup)?.shellArea ?? 'unknown';
}

export function resolvePhonePlacement(navRoot, lookup = buildLookup())
{
  return resolveRoot(navRoot, lookup)?.phoneNav ?? 'none';
}

export function collectPhoneRoots(roots = rootDefinitions, placement)
{
  return (roots ?? []).filter((root) => root.phoneNav === placement);
}