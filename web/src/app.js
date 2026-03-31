import { renderCompositeStudioPage } from '@modules/composite/page.js';

const PageControllers = {
  'tools.composite': renderCompositeStudioPage,
};

function getMetaContent(name, documentRef = document)
{
  const meta = documentRef.querySelector(`meta[name="${name}"]`);
  return meta?.getAttribute('content') ?? '';
}

export function readPageContext(documentRef = document)
{
  return {
    shellTemplate: getMetaContent('picoled:shell-template', documentRef),
    navRoot: getMetaContent('picoled:nav-root', documentRef),
    currentPage: getMetaContent('picoled:current-page', documentRef),
  };
}

export function findPageRoot(documentRef = document)
{
  return documentRef.querySelector('[data-shell-slot="page"]');
}

function renderBootstrapError(root, message)
{
  root.innerHTML = `
    <section class="empty-state">
      <h1>Page unavailable</h1>
      <p>${message}</p>
    </section>
  `;
}

export async function bootstrapShell(documentRef = document)
{
  const root = findPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  const pageContext = readPageContext(documentRef);
  const controller = PageControllers[pageContext.currentPage] ?? null;
  if (controller === null)
  {
    renderBootstrapError(root, `No runtime page controller is registered for '${pageContext.currentPage || 'unknown'}'.`);
    return;
  }

  await controller(root, { pageContext, document: documentRef });
}
