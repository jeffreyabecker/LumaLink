import test from 'node:test';
import assert from 'node:assert/strict';

import { applyShellHtmlTransform, validatePageMetadata } from '../build/shellHtml.js';


test('applyShellHtmlTransform renders shell navigation and preserves page slot', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.tools" />
  <meta name="picoled:current-page" content="tools.composite" />
  <title>PicoLED UI</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
  <script type="module">
    import '@modules/composite/page.js';
  </script>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'tools.composite',
        label: 'Composite',
        parentId: 'root.tools',
        order: 30,
        sourceModule: 'composite'
      },
      {
        id: 'tools.render_stream',
        label: 'Render Stream',
        parentId: 'root.tools',
        order: 60,
        sourceModule: 'render_stream'
      }
    ]
  };

  const result = applyShellHtmlTransform(html, 'web/index.html', manifest);
  assert.equal(result.errors.length, 0);
  assert.match(result.html, /data-shell-template="app-shell"/);
  assert.match(result.html, /data-shell-navigation/);
  assert.match(result.html, /Composite/);
  assert.match(result.html, /Render Stream/);
  assert.match(result.html, /aria-current="page"/);
  assert.match(result.html, /<main id="app" data-shell-slot="page"><\/main>/);
  assert.match(result.html, /import '@modules\/composite\/page\.js';/);
});


test('validatePageMetadata rejects unknown shell template and page ids', () => {
  const errors = validatePageMetadata(
    {
      pagePath: 'web/index.html',
      shellTemplate: 'missing-template',
      navRoot: 'root.tools',
      currentPage: 'tools.unknown',
    },
    {
      entries: [
        {
          id: 'tools.composite',
          label: 'Composite',
          parentId: 'root.tools',
          order: 30,
          sourceModule: 'composite'
        }
      ]
    }
  );

  assert.deepEqual(
    errors.map((error) => error.code),
    ['unknown-shell-template', 'unknown-current-page']
  );
});