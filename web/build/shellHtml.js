import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import posthtml from 'posthtml';
import { render } from 'posthtml-render';

import {
  collectPhoneNavRoots,
  buildShellRootLookup,
  resolvePhoneNavPlacement,
  resolveShellArea,
  resolveShellRootLabel,
  shellRootDefinitions,
} from '../src/shellRoots.js';

const shellIncludeRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', 'include');
const defaultAppIconHref = 'data:image/svg+xml,%3Csvg xmlns=%22http://www.w3.org/2000/svg%22 viewBox=%220 0 64 64%22%3E%3Ctext x=%2250%25%22 y=%2250%25%22 dominant-baseline=%22central%22 text-anchor=%22middle%22 font-size=%2252%22%3E%F0%9F%8C%A0%3C/text%3E%3C/svg%3E';

function toLabelFragment(value)
{
  const fragment = String(value || '').trim();
  if (!fragment)
  {
    return 'Shell';
  }

  return fragment
    .split(/[._-]+/)
    .filter(Boolean)
    .map((part) => part.charAt(0).toUpperCase() + part.slice(1))
    .join(' ');
}

function stripHtmlExtension(value)
{
  return value.replace(/\.html?$/i, '');
}

function collectNodeText(node)
{
  if (typeof node === 'string')
  {
    return node;
  }

  if (typeof node !== 'object' || node === null)
  {
    return '';
  }

  return (node.content ?? []).map((child) => collectNodeText(child)).join('');
}

function isIconRel(value)
{
  return String(value || '')
    .split(/\s+/)
    .filter(Boolean)
    .some((token) => token === 'icon' || token === 'apple-touch-icon' || token === 'mask-icon');
}

function isIconLinkNode(node)
{
  return typeof node === 'object'
    && node !== null
    && node.tag === 'link'
    && isIconRel(node.attrs?.rel);
}

function hasIconLink(nodes)
{
  return (nodes ?? []).some((node) => isIconLinkNode(node));
}

function findDocumentTitle(documentTree)
{
  const head = findFirstElement(documentTree, 'head');
  if (head === null)
  {
    return null;
  }

  for (const node of head.content ?? [])
  {
    if (typeof node !== 'object' || node === null || node.tag !== 'title')
    {
      continue;
    }

    const title = collectNodeText(node).trim();
    return title || null;
  }

  return null;
}

function inferTitleFromPagePath(pagePath)
{
  const normalizedPath = String(pagePath || '').replace(/\\/g, '/');
  const pathSegments = normalizedPath.split('/').filter(Boolean);
  const titleParts = [];

  const modulesIndex = pathSegments.indexOf('modules');
  if (modulesIndex >= 0 && pathSegments.length > modulesIndex + 1)
  {
    titleParts.push(toLabelFragment(pathSegments[modulesIndex + 1]));

    const webIndex = pathSegments.indexOf('web', modulesIndex + 2);
    const relativeSegments = (webIndex >= 0 ? pathSegments.slice(webIndex + 1) : pathSegments.slice(modulesIndex + 2))
      .map((segment) => stripHtmlExtension(segment))
      .filter(Boolean);

    if (relativeSegments.at(-1) === 'index')
    {
      relativeSegments.pop();
    }

    titleParts.push(...relativeSegments.map((segment) => toLabelFragment(segment)));
  }
  else
  {
    const fallbackSegments = pathSegments
      .map((segment) => stripHtmlExtension(segment))
      .filter(Boolean);

    if (fallbackSegments.at(-1) === 'index')
    {
      fallbackSegments.pop();
    }

    titleParts.push(...fallbackSegments.map((segment) => toLabelFragment(segment)));
  }

  return titleParts.filter(Boolean).join(' ') || 'Shell';
}

function createDiagnostic(code, message, extras = {})
{
  return {
    code,
    message,
    ...extras,
  };
}

function createElement(tag, attrs = {}, content = [])
{
  return {
    tag,
    attrs,
    content,
  };
}

function cloneNodes(nodes)
{
  return JSON.parse(JSON.stringify(nodes ?? []));
}

function loadTemplateDocument(templatePath)
{
  const templateHtml = fs.readFileSync(templatePath, 'utf8');
  return posthtml().process(templateHtml, { sync: true, recognizeSelfClosing: true });
}

function walkNodes(nodes, visitor)
{
  for (const node of nodes ?? [])
  {
    if (typeof node !== 'object' || node === null)
    {
      continue;
    }

    visitor(node);
    walkNodes(node.content, visitor);
  }
}

function findFirstElement(nodes, tagName)
{
  let match = null;
  walkNodes(nodes, (node) => {
    if (match !== null)
    {
      return;
    }

    if (node.tag === tagName)
    {
      match = node;
    }
  });
  return match;
}

function findFirstElementByAttribute(nodes, attributeName, attributeValue = null)
{
  let match = null;
  walkNodes(nodes, (node) => {
    if (match !== null)
    {
      return;
    }

    const attrs = node.attrs ?? {};
    if (!(attributeName in attrs))
    {
      return;
    }

    if (attributeValue !== null && attrs[attributeName] !== attributeValue)
    {
      return;
    }

    match = node;
  });
  return match;
}

function replaceFirstElementByAttribute(nodes, attributeName, attributeValue, replacementNodes)
{
  for (let index = 0; index < (nodes ?? []).length; index += 1)
  {
    const node = nodes[index];
    if (typeof node !== 'object' || node === null)
    {
      continue;
    }

    const attrs = node.attrs ?? {};
    if (attributeName in attrs && attrs[attributeName] === attributeValue)
    {
      nodes.splice(index, 1, ...cloneNodes(replacementNodes));
      return true;
    }

    if (replaceFirstElementByAttribute(node.content, attributeName, attributeValue, replacementNodes))
    {
      return true;
    }
  }

  return false;
}

function findMetaContent(documentTree, name)
{
  const head = findFirstElement(documentTree, 'head');
  if (head === null)
  {
    return null;
  }

  for (const node of head.content ?? [])
  {
    if (typeof node !== 'object' || node === null || node.tag !== 'meta')
    {
      continue;
    }

    if (node.attrs?.name === name)
    {
      return node.attrs?.content ?? '';
    }
  }

  return null;
}

function splitBodyContent(body)
{
  const pageNodes = [];
  const scriptNodes = [];

  for (const node of body.content ?? [])
  {
    if (typeof node === 'object' && node !== null && node.tag === 'script')
    {
      scriptNodes.push(node);
      continue;
    }

    pageNodes.push(node);
  }

  return {
    pageNodes,
    scriptNodes,
  };
}

function splitHeadContent(head, fallbackDocumentTitle = null)
{
  const pageHeadNodes = [];
  let foundTitle = false;
  for (const node of head.content ?? [])
  {
    if (typeof node !== 'object' || node === null)
    {
      continue;
    }

    if (node.tag === 'meta' && node.attrs?.name?.startsWith('picoled:'))
    {
      pageHeadNodes.push(node);
      continue;
    }

    if (node.tag === 'title')
    {
      foundTitle = true;
      pageHeadNodes.push(node);
      continue;
    }

    if (isIconLinkNode(node))
    {
      pageHeadNodes.push(node);
    }
  }

  if (!foundTitle && fallbackDocumentTitle)
  {
    pageHeadNodes.push(createElement('title', {}, [fallbackDocumentTitle]));
  }

  return {
    pageHeadNodes,
  };
}

function hasShellSlot(nodes)
{
  let found = false;
  walkNodes(nodes, (node) => {
    if (node.attrs?.['data-shell-slot'] === 'page')
    {
      found = true;
    }
  });
  return found;
}

export function parsePageMetadata(html, pagePath)
{
  const document = posthtml().process(html, { sync: true, recognizeSelfClosing: true });
  return {
    pagePath,
    shellTemplate: findMetaContent(document.tree, 'picoled:shell-template'),
    shellTitle: findMetaContent(document.tree, 'picoled:shell-title'),
    documentTitle: findDocumentTitle(document.tree),
    navRoot: findMetaContent(document.tree, 'picoled:nav-root'),
    currentPage: findMetaContent(document.tree, 'picoled:current-page'),
  };
}

function buildEntryLookup(entries)
{
  return new Map(entries.map((entry) => [entry.id, entry]));
}

function resolveNavigationRoots(navigationManifest)
{
  const manifestRoots = navigationManifest?.roots;
  if (Array.isArray(manifestRoots) && manifestRoots.length > 0)
  {
    return manifestRoots;
  }

  return shellRootDefinitions;
}

function createRootRouteMap(roots, routeByPageId = new Map(), entries = [])
{
  const branchLeads = new Map();

  for (const entry of entries)
  {
    if (!entry.parentId?.startsWith?.('root.'))
    {
      continue;
    }

    if (!routeByPageId.has(entry.id) || branchLeads.has(entry.parentId))
    {
      continue;
    }

    branchLeads.set(entry.parentId, routeByPageId.get(entry.id));
  }

  return new Map((roots ?? []).map((root) => [root.id, branchLeads.get(root.id) ?? '#']));
}

function buildChildrenLookup(entries)
{
  const children = new Map();
  for (const entry of entries)
  {
    if (!children.has(entry.parentId))
    {
      children.set(entry.parentId, []);
    }

    children.get(entry.parentId).push(entry);
  }

  for (const items of children.values())
  {
    items.sort((left, right) => left.order - right.order || left.id.localeCompare(right.id));
  }

  return children;
}

function collectSettingsOverviewEntries(entries, routeByPageId = new Map())
{
  const childrenLookup = buildChildrenLookup(entries);
  const collected = [];

  const visit = (parentId, lineage = []) => {
    for (const entry of childrenLookup.get(parentId) ?? [])
    {
      if (entry.id === 'settings.overview')
      {
        visit(entry.id, lineage);
        continue;
      }

      const nextLineage = [...lineage, entry.label];
      const routePath = routeByPageId.get(entry.id) ?? null;
      if (routePath)
      {
        collected.push({
          ...entry,
          routePath,
          lineage,
        });
      }

      visit(entry.id, nextLineage);
    }
  };

  visit('root.settings');
  return collected;
}

function renderSettingsOverviewNodes(entries, routeByPageId = new Map())
{
  const settingsEntries = collectSettingsOverviewEntries(entries, routeByPageId);
  const groups = new Map();

  for (const entry of settingsEntries)
  {
    const groupKey = entry.sourceModule;
    if (!groups.has(groupKey))
    {
      groups.set(groupKey, []);
    }

    groups.get(groupKey).push(entry);
  }

  const groupNodes = Array.from(groups.entries())
    .sort(([left], [right]) => left.localeCompare(right))
    .map(([sourceModule, moduleEntries]) => createElement('article', { class: 'settings-index__group' }, [
      createElement('p', { class: 'stack-label' }, [toLabelFragment(sourceModule)]),
      createElement('ul', { class: 'settings-index__list' }, moduleEntries.map((entry) => createElement('li', { class: 'settings-index__item' }, [
        createElement('a', { class: 'settings-index__link', href: entry.routePath }, [entry.label]),
        ...(entry.lineage.length > 0
          ? [createElement('p', { class: 'settings-index__meta' }, [entry.lineage.join(' / ')])]
          : []),
      ]))),
    ]));

  return [
    createElement('div', { class: 'app-shell settings-index' }, [
      createElement('section', { class: 'panel' }, [
        createElement('p', { class: 'eyebrow' }, ['Settings']),
        createElement('h2', { class: 'section-title' }, ['Available settings pages']),
        createElement('p', { class: 'panel-copy' }, ['This shell-owned page is generated from the settings routes contributed by enabled modules.']),
        ...(groupNodes.length > 0
          ? [createElement('div', { class: 'settings-index__groups' }, groupNodes)]
          : [createElement('div', { class: 'notice-card is-warning settings-index__empty' }, [
            createElement('p', { class: 'panel-copy' }, ['No module settings pages are currently registered for this build.']),
          ])]),
      ]),
    ]),
  ];
}

function getAncestorIds(entryLookup, entryId)
{
  const ancestorIds = new Set();
  let currentEntry = entryLookup.get(entryId) ?? null;
  while (currentEntry)
  {
    ancestorIds.add(currentEntry.id);
    const parentId = currentEntry.parentId;
    if (!parentId || parentId.startsWith('root.'))
    {
      break;
    }

    currentEntry = entryLookup.get(parentId) ?? null;
  }

  return ancestorIds;
}

function renderNavigationNodes(entries, navRoot, currentPage, routeByPageId = new Map(), rootLookup = buildShellRootLookup())
{
  const entryLookup = buildEntryLookup(entries);
  const childrenLookup = buildChildrenLookup(entries);
  const activeTrail = getAncestorIds(entryLookup, currentPage);
  const navRootLabel = resolveShellRootLabel(navRoot, rootLookup) ?? toLabelFragment(navRoot.replace(/^root\./, ''));

  const renderBranch = (parentId) => {
    const branchEntries = childrenLookup.get(parentId) ?? [];
    if (branchEntries.length === 0)
    {
      return [];
    }

    return [
      createElement(
        'ul',
        { class: 'picoled-shell__nav-list' },
        branchEntries.map((entry) => {
          const classNames = ['picoled-shell__nav-link'];
          const current = entry.id === currentPage;
          if (current)
          {
            classNames.push('is-current');
          }
          else if (activeTrail.has(entry.id))
          {
            classNames.push('is-ancestor');
          }

          const linkAttrs = {
            class: classNames.join(' '),
            href: routeByPageId.get(entry.id) ?? '#',
            'data-nav-id': entry.id,
          };
          if (current)
          {
            linkAttrs['aria-current'] = 'page';
          }

          return createElement('li', { class: 'picoled-shell__nav-item' }, [
            createElement('a', linkAttrs, [entry.label]),
            ...renderBranch(entry.id),
          ]);
        })
      )
    ];
  };

  return [
    createElement('div', { class: 'picoled-shell__nav-header' }, [navRootLabel]),
    ...renderBranch(navRoot),
  ];
}

function renderDestinationNodes(roots, currentDestinationId, rootRouteMap = new Map(), placement)
{
  const destinationRoots = placement
    ? collectPhoneNavRoots(roots, placement)
    : (roots ?? []);

  if (destinationRoots.length === 0)
  {
    return [];
  }

  const listClassName = placement === 'more'
    ? 'picoled-shell__destination-list picoled-shell__destination-list--more'
    : 'picoled-shell__destination-list picoled-shell__destination-list--bottom';

  return [createElement(
    'ul',
    { class: listClassName },
    destinationRoots.map((root) => {
      const classNames = ['picoled-shell__destination-link'];
      const isCurrent = root.destinationId === currentDestinationId;
      if (isCurrent)
      {
        classNames.push('is-current');
      }

      const linkAttrs = {
        class: classNames.join(' '),
        href: rootRouteMap.get(root.id) ?? '#',
        'data-shell-destination-id': root.destinationId,
        'data-shell-nav-root': root.id,
      };
      if (isCurrent)
      {
        linkAttrs['aria-current'] = 'page';
      }

      return createElement('li', { class: 'picoled-shell__destination-item' }, [
        createElement('a', linkAttrs, [root.label]),
      ]);
    })
  )];
}

export function renderNavigationHtml(entries, navRoot, currentPage, routeByPageId = new Map(), rootLookup = buildShellRootLookup())
{
  const navigationNodes = renderNavigationNodes(entries, navRoot, currentPage, routeByPageId, rootLookup);
  return render(navigationNodes);
}

export const shellTemplateRegistry = {
  'app-shell': {
    description: 'Default application chrome with navigation and content panes',
    templatePath: path.resolve(shellIncludeRoot, 'app-shell.html'),
    render({ pageHeadNodes, pageNodes, pageScriptNodes, pageContext, navigationNodes, phoneBottomNavigationNodes, phoneMoreNavigationNodes, pagePolicy })
    {
      const templateDocument = loadTemplateDocument(this.templatePath);
      const templateTree = cloneNodes(templateDocument.tree);
      const pageHeadSlotReplaced = replaceFirstElementByAttribute(
        templateTree,
        'data-shell-template-slot',
        'page-head',
        pageHeadNodes
      );
      const shellRoot = findFirstElementByAttribute(templateTree, 'data-shell-root');
      const titleSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'title');
      const navRootLabelSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'nav-root-label');
      const navigationSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'navigation');
      const phoneBottomNavigationSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'phone-bottom-navigation');
      const phoneMoreNavigationSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'phone-more-navigation');
      const settingsEntry = findFirstElementByAttribute(templateTree, 'data-shell-settings-entry');
      const pageSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'page');
      const body = findFirstElement(templateTree, 'body');

      if (!pageHeadSlotReplaced || shellRoot === null || titleSlot === null || navRootLabelSlot === null || navigationSlot === null || phoneBottomNavigationSlot === null || phoneMoreNavigationSlot === null || pageSlot === null || body === null)
      {
        throw new Error(`Template '${pageContext.shellTemplate}' is missing required shell slots.`);
      }

      delete shellRoot.attrs['data-shell-root'];
      shellRoot.attrs['data-shell-template'] = pageContext.shellTemplate;
      shellRoot.attrs['data-nav-root'] = pageContext.navRoot;
      shellRoot.attrs['data-current-page'] = pageContext.currentPage;
      shellRoot.attrs['data-shell-page-title'] = pageContext.resolvedShellTitle;
      shellRoot.attrs['data-shell-nav-root-label'] = pagePolicy.navRootLabel;
      shellRoot.attrs['data-shell-destination-id'] = pagePolicy.destinationId;
      shellRoot.attrs['data-shell-phone-nav-placement'] = pagePolicy.phoneNavPlacement;
      shellRoot.attrs['data-shell-phone-bottom-destinations'] = pagePolicy.phoneBottomDestinationIds.join(' ');
      shellRoot.attrs['data-shell-phone-more-destinations'] = pagePolicy.phoneMoreDestinationIds.join(' ');
      shellRoot.attrs['data-shell-status-density'] = 'full';
      shellRoot.attrs['data-shell-more-open'] = 'false';

      delete titleSlot.attrs['data-shell-template-slot'];
      titleSlot.content = [pageContext.resolvedShellTitle];

      delete navRootLabelSlot.attrs['data-shell-template-slot'];
      navRootLabelSlot.content = [pagePolicy.navRootLabel];

      delete navigationSlot.attrs['data-shell-template-slot'];
      navigationSlot.content = cloneNodes(navigationNodes);

  delete phoneBottomNavigationSlot.attrs['data-shell-template-slot'];
  phoneBottomNavigationSlot.content = cloneNodes(phoneBottomNavigationNodes);

  delete phoneMoreNavigationSlot.attrs['data-shell-template-slot'];
  phoneMoreNavigationSlot.content = cloneNodes(phoneMoreNavigationNodes);

      if (settingsEntry !== null)
      {
        if (pagePolicy.settingsEntryRoute)
        {
          settingsEntry.attrs.href = pagePolicy.settingsEntryRoute;
          delete settingsEntry.attrs.hidden;
        }
        else
        {
          settingsEntry.attrs.hidden = 'hidden';
          settingsEntry.attrs.href = '#';
        }
      }

      delete pageSlot.attrs['data-shell-template-slot'];
      pageSlot.content = cloneNodes(pageNodes);
      body.content.push(...cloneNodes(pageScriptNodes));

      return templateTree;
    }
  }
};

export function validatePageMetadata(pageContext, navigationManifest)
{
  const errors = [];
  const pagePath = pageContext.pagePath;
  const entryLookup = buildEntryLookup(navigationManifest.entries ?? []);
  const rootLookup = buildShellRootLookup(resolveNavigationRoots(navigationManifest));

  if (!pageContext.shellTemplate)
  {
    errors.push(createDiagnostic('missing-shell-template', 'Missing picoled:shell-template metadata.', {
      pagePath,
      field: 'picoled:shell-template',
    }));
  }
  else if (!shellTemplateRegistry[pageContext.shellTemplate])
  {
    errors.push(createDiagnostic('unknown-shell-template', `Unknown shell template '${pageContext.shellTemplate}'.`, {
      pagePath,
      field: 'picoled:shell-template',
    }));
  }

  if (!pageContext.navRoot)
  {
    errors.push(createDiagnostic('missing-nav-root', 'Missing picoled:nav-root metadata.', {
      pagePath,
      field: 'picoled:nav-root',
    }));
  }
  else if (!rootLookup.has(pageContext.navRoot))
  {
    errors.push(createDiagnostic('invalid-nav-root', `Unknown shell nav root '${pageContext.navRoot}'.`, {
      pagePath,
      field: 'picoled:nav-root',
    }));
  }

  if (!pageContext.currentPage)
  {
    errors.push(createDiagnostic('missing-current-page', 'Missing picoled:current-page metadata.', {
      pagePath,
      field: 'picoled:current-page',
    }));
  }
  else if (!entryLookup.has(pageContext.currentPage))
  {
    errors.push(createDiagnostic('unknown-current-page', `Unknown current page '${pageContext.currentPage}'.`, {
      pagePath,
      field: 'picoled:current-page',
    }));
  }

  if (errors.length > 0)
  {
    return errors;
  }

  let currentEntry = entryLookup.get(pageContext.currentPage) ?? null;
  let foundNavRoot = false;
  while (currentEntry)
  {
    if (currentEntry.parentId === pageContext.navRoot)
    {
      foundNavRoot = true;
      break;
    }

    if (!currentEntry.parentId || currentEntry.parentId.startsWith('root.'))
    {
      break;
    }

    currentEntry = entryLookup.get(currentEntry.parentId) ?? null;
  }

  if (!foundNavRoot)
  {
    errors.push(createDiagnostic(
      'page-outside-nav-root',
      `Current page '${pageContext.currentPage}' does not belong to nav root '${pageContext.navRoot}'.`,
      {
        pagePath,
        field: 'picoled:current-page',
      }
    ));
  }

  return errors;
}

export function applyShellHtmlTransform(html, pagePath, navigationManifest, routeByPageId = new Map())
{
  const pageContext = parsePageMetadata(html, pagePath);
  const navigationRoots = resolveNavigationRoots(navigationManifest);
  const rootLookup = buildShellRootLookup(navigationRoots);
  const currentRoot = rootLookup.get(pageContext.navRoot) ?? null;
  const rootRouteMap = createRootRouteMap(navigationRoots, routeByPageId, navigationManifest.entries ?? []);
  pageContext.resolvedShellTitle = pageContext.shellTitle || pageContext.documentTitle || inferTitleFromPagePath(pagePath);
  pageContext.resolvedDocumentTitle = pageContext.documentTitle || pageContext.resolvedShellTitle;
  const errors = validatePageMetadata(pageContext, navigationManifest);
  const document = posthtml().process(html, { sync: true, recognizeSelfClosing: true });
  const head = findFirstElement(document.tree, 'head');
  const body = findFirstElement(document.tree, 'body');

  if (head === null)
  {
    errors.push(createDiagnostic('missing-head', 'HTML entry must contain a <head> element.', {
      pagePath,
      field: 'head',
    }));
  }
  if (body === null)
  {
    errors.push(createDiagnostic('missing-body', 'HTML entry must contain a <body> element.', {
      pagePath,
      field: 'body',
    }));
  }
  else
  {
    const { pageNodes } = splitBodyContent(body);
    if (!hasShellSlot(pageNodes))
    {
      errors.push(createDiagnostic('missing-shell-slot', 'HTML entry must include one data-shell-slot="page" placeholder.', {
        pagePath,
        field: 'body',
      }));
    }
  }

  if (errors.length > 0)
  {
    return {
      errors,
      html,
    };
  }

  const { pageHeadNodes } = splitHeadContent(head, pageContext.resolvedDocumentTitle);
  if (!hasIconLink(pageHeadNodes))
  {
    pageHeadNodes.push(createElement('link', {
      rel: 'icon',
      type: 'image/svg+xml',
      href: defaultAppIconHref,
      'data-shell-default-icon': 'shooting-star',
    }));
  }
  const { pageNodes, scriptNodes } = splitBodyContent(body);
  const renderedPageNodes = pageContext.currentPage === 'settings.overview'
    ? renderSettingsOverviewNodes(navigationManifest.entries ?? [], routeByPageId)
    : pageNodes;
  const pagePolicy = {
    destinationId: currentRoot?.destinationId ?? 'unknown',
    shellArea: resolveShellArea(pageContext.navRoot, rootLookup),
    navRootLabel: resolveShellRootLabel(pageContext.navRoot, rootLookup) ?? toLabelFragment(pageContext.navRoot.replace(/^root\./, '')),
    phoneNavPlacement: resolvePhoneNavPlacement(pageContext.navRoot, rootLookup),
    phoneBottomDestinationIds: collectPhoneNavRoots(navigationRoots, 'bottom').map((root) => root.destinationId),
    phoneMoreDestinationIds: collectPhoneNavRoots(navigationRoots, 'more').map((root) => root.destinationId),
    rootRoutes: Object.fromEntries(rootRouteMap),
    settingsEntryRoute: routeByPageId.get('settings.overview') ?? null,
  };
  const navigationNodes = renderNavigationNodes(
    navigationManifest.entries ?? [],
    pageContext.navRoot,
    pageContext.currentPage,
    routeByPageId,
    rootLookup
  );
  const phoneBottomNavigationNodes = renderDestinationNodes(
    navigationRoots,
    pagePolicy.destinationId,
    rootRouteMap,
    'bottom'
  );
  const phoneMoreNavigationNodes = renderDestinationNodes(
    navigationRoots,
    pagePolicy.destinationId,
    rootRouteMap,
    'more'
  );
  const template = shellTemplateRegistry[pageContext.shellTemplate];

  const renderedTemplateTree = template.render({
    pageHeadNodes: cloneNodes(pageHeadNodes),
    pageNodes: cloneNodes(renderedPageNodes),
    pageScriptNodes: cloneNodes(scriptNodes),
    navigationNodes,
    phoneBottomNavigationNodes,
    phoneMoreNavigationNodes,
    pageContext,
    pagePolicy,
  });

  return {
    errors: [],
    html: render(renderedTemplateTree),
  };
}

function writeDiagnosticsFile(diagnosticsPath, target, errors)
{
  const payload = {
    contractVersion: 1,
    generatedBy: 'web/build/shellHtml.js',
    target,
    errors,
  };
  fs.mkdirSync(path.dirname(diagnosticsPath), { recursive: true });
  fs.writeFileSync(diagnosticsPath, `${JSON.stringify(payload, null, 2)}\n`, 'utf8');
}

export function createShellHtmlPlugin({ webRoot, repoRoot, pageInputs = [] })
{
  const navigationManifestPath = path.resolve(webRoot, 'generated/navigation.generated.json');
  const diagnosticsPath = path.resolve(webRoot, 'generated/navigation-diagnostics.generated.json');
  const target = process.env.PICOLED_BUILD_TARGET ?? null;
  const sourcePageLookup = new Map(
    pageInputs.map((pageInput) => [path.resolve(pageInput.inputPath), path.resolve(pageInput.sourcePath)])
  );
  const routeByPageId = new Map(
    pageInputs
      .filter((pageInput) => typeof pageInput.currentPage === 'string' && pageInput.currentPage.length > 0)
      .map((pageInput) => [pageInput.currentPage, pageInput.routePath])
  );

  return {
    name: 'picoled-shell-html',
    configResolved()
    {
      writeDiagnosticsFile(diagnosticsPath, target, []);
    },
    transformIndexHtml: {
      order: 'pre',
      handler(html, context)
      {
        const navigationManifest = JSON.parse(fs.readFileSync(navigationManifestPath, 'utf8'));
        const sourcePath = sourcePageLookup.get(path.resolve(context.filename)) ?? context.filename;
        const pagePath = path.relative(repoRoot, sourcePath).split(path.sep).join('/');
        const result = applyShellHtmlTransform(html, pagePath, navigationManifest, routeByPageId);
        if (result.errors.length > 0)
        {
          writeDiagnosticsFile(diagnosticsPath, target, result.errors);
          throw new Error(result.errors.map((error) => error.message).join('\n'));
        }

        writeDiagnosticsFile(diagnosticsPath, target, []);
        return result.html;
      }
    }
  };
}