import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import posthtml from 'posthtml';
import { render } from 'posthtml-render';

const shellIncludeRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', 'include');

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

function splitHeadContent(head)
{
  const pageHeadNodes = [];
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
      pageHeadNodes.push(node);
    }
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
    navRoot: findMetaContent(document.tree, 'picoled:nav-root'),
    currentPage: findMetaContent(document.tree, 'picoled:current-page'),
  };
}

function buildEntryLookup(entries)
{
  return new Map(entries.map((entry) => [entry.id, entry]));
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

function renderNavigationNodes(entries, navRoot, currentPage)
{
  const entryLookup = buildEntryLookup(entries);
  const childrenLookup = buildChildrenLookup(entries);
  const activeTrail = getAncestorIds(entryLookup, currentPage);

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
            href: '#',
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
    createElement('div', { class: 'picoled-shell__nav-header' }, [toLabelFragment(navRoot.replace(/^root\./, ''))]),
    ...renderBranch(navRoot),
  ];
}

export function renderNavigationHtml(entries, navRoot, currentPage)
{
  const navigationNodes = renderNavigationNodes(entries, navRoot, currentPage);
  return render(navigationNodes);
}

export const shellTemplateRegistry = {
  'app-shell': {
    description: 'Default application chrome with navigation and content panes',
    templatePath: path.resolve(shellIncludeRoot, 'app-shell.html'),
    render({ pageHeadNodes, pageNodes, pageScriptNodes, pageContext, navigationNodes })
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
      const pageSlot = findFirstElementByAttribute(templateTree, 'data-shell-template-slot', 'page');
      const body = findFirstElement(templateTree, 'body');

      if (!pageHeadSlotReplaced || shellRoot === null || titleSlot === null || navRootLabelSlot === null || navigationSlot === null || pageSlot === null || body === null)
      {
        throw new Error(`Template '${pageContext.shellTemplate}' is missing required shell slots.`);
      }

      delete shellRoot.attrs['data-shell-root'];
      shellRoot.attrs['data-shell-template'] = pageContext.shellTemplate;
      shellRoot.attrs['data-nav-root'] = pageContext.navRoot;
      shellRoot.attrs['data-current-page'] = pageContext.currentPage;

      delete titleSlot.attrs['data-shell-template-slot'];
      titleSlot.content = [toLabelFragment(pageContext.currentPage.split('.').slice(-1)[0])];

      delete navRootLabelSlot.attrs['data-shell-template-slot'];
      navRootLabelSlot.content = [toLabelFragment(pageContext.navRoot.replace(/^root\./, ''))];

      delete navigationSlot.attrs['data-shell-template-slot'];
      navigationSlot.content = cloneNodes(navigationNodes);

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
  else if (!pageContext.navRoot.startsWith('root.'))
  {
    errors.push(createDiagnostic('invalid-nav-root', `Invalid nav root '${pageContext.navRoot}'.`, {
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

export function applyShellHtmlTransform(html, pagePath, navigationManifest)
{
  const pageContext = parsePageMetadata(html, pagePath);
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

  const { pageHeadNodes } = splitHeadContent(head);
  const { pageNodes, scriptNodes } = splitBodyContent(body);
  const navigationNodes = renderNavigationNodes(navigationManifest.entries ?? [], pageContext.navRoot, pageContext.currentPage);
  const template = shellTemplateRegistry[pageContext.shellTemplate];

  const renderedTemplateTree = template.render({
    pageHeadNodes: cloneNodes(pageHeadNodes),
    pageNodes: cloneNodes(pageNodes),
    pageScriptNodes: cloneNodes(scriptNodes),
    navigationNodes,
    pageContext,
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

export function createShellHtmlPlugin({ webRoot, repoRoot })
{
  const navigationManifestPath = path.resolve(webRoot, 'src/modules/navigation.generated.json');
  const diagnosticsPath = path.resolve(webRoot, 'src/modules/navigation-diagnostics.generated.json');
  const target = process.env.PICOLED_BUILD_TARGET ?? null;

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
        const pagePath = path.relative(repoRoot, context.filename).split(path.sep).join('/');
        const result = applyShellHtmlTransform(html, pagePath, navigationManifest);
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