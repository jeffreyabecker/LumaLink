import test from 'node:test';
import assert from 'node:assert/strict';

import { applyShellHtmlTransform, validatePageMetadata } from '../build/shellHtml.js';
import { toPublicRoute } from '../build/pageInputs.js';


test('applyShellHtmlTransform renders shell navigation and preserves page slot', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.outputs" />
  <title>Output Management</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
  <script type="module">
    import '@modules/web_frontend/settings/outputs/page.js';
  </script>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'settings.outputs',
        label: 'Outputs',
        parentId: 'root.settings',
        order: 20,
        sourceModule: 'web_frontend'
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

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/settings/outputs/index.html',
    manifest,
    new Map([
      ['settings.outputs', toPublicRoute('settings/outputs/index.html')],
      ['tools.render_stream', toPublicRoute('tools/render-stream/index.html')]
    ])
  );
  assert.equal(result.errors.length, 0);
  assert.match(result.html, /data-shell-template="app-shell"/);
  assert.match(result.html, /data-shell-area="settings"/);
  assert.match(result.html, /data-shell-phone-nav-placement="more"/);
  assert.match(result.html, /data-shell-navigation/);
  assert.match(result.html, /data-shell-control-strip/);
  assert.match(result.html, /data-shell-control-authority/);
  assert.match(result.html, /data-shell-power-toggle/);
  assert.match(result.html, /data-shell-dock-power-toggle/);
  assert.match(result.html, /data-shell-dock-brightness-toggle/);
  assert.match(result.html, /data-shell-dock-status-toggle/);
  assert.match(result.html, /data-shell-phone-nav/);
  assert.match(result.html, /data-shell-more-toggle/);
  assert.match(result.html, /data-shell-phone-more-surface/);
  assert.match(result.html, /Outputs/);
  assert.match(result.html, /<div class="picoled-shell__nav-header">Settings<\/div>/);
  assert.match(result.html, /<h1 class="picoled-shell__title">Output Management<\/h1>/);
  assert.match(result.html, /aria-current="page"/);
  assert.match(result.html, /<main id="app" data-shell-slot="page"><\/main>/);
  assert.match(result.html, /import '@modules\/web_frontend\/settings\/outputs\/page\.js';/);
});


test('validatePageMetadata rejects unknown shell template and page ids', () => {
  const errors = validatePageMetadata(
    {
      pagePath: 'modules/web_frontend/web/settings/outputs/index.html',
      shellTemplate: 'missing-template',
      navRoot: 'root.settings',
      currentPage: 'settings.unknown',
    },
    {
      entries: [
        {
          id: 'settings.outputs',
          label: 'Outputs',
          parentId: 'root.settings',
          order: 20,
          sourceModule: 'web_frontend'
        }
      ]
    }
  );

  assert.deepEqual(
    errors.map((error) => error.code),
    ['unknown-shell-template', 'unknown-current-page']
  );
});


test('validatePageMetadata rejects unknown shell nav roots even with a root prefix', () => {
  const errors = validatePageMetadata(
    {
      pagePath: 'modules/web_frontend/web/settings/outputs/index.html',
      shellTemplate: 'app-shell',
      navRoot: 'root.unknown',
      currentPage: 'settings.outputs',
    },
    {
      entries: [
        {
          id: 'settings.outputs',
          label: 'Outputs',
          parentId: 'root.settings',
          order: 20,
          sourceModule: 'web_frontend'
        }
      ]
    }
  );

  assert.deepEqual(
    errors.map((error) => error.code),
    ['invalid-nav-root']
  );
});


test('applyShellHtmlTransform renders shell navigation links from shell-owned route policy', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.outputs" />
  <title>Output Management</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'settings.outputs',
        label: 'Outputs',
        parentId: 'root.settings',
        order: 20,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/settings/outputs/index.html',
    manifest,
    new Map([['settings.outputs', toPublicRoute('settings/outputs/index.html')]])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /href="\/settings\/outputs\/"/);
});


test('applyShellHtmlTransform renders settings-hosted segments route links', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.segments" />
  <title>Segments</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'settings.segments',
        label: 'Segments',
        parentId: 'root.settings',
        order: 30,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/settings/segments/index.html',
    manifest,
    new Map([['settings.segments', toPublicRoute('settings/segments/index.html')]])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /href="\/settings\/segments\/"/);
  assert.match(result.html, /aria-current="page"/);
});


test('applyShellHtmlTransform exposes shell-owned settings entry point when settings route exists', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.home" />
  <meta name="picoled:current-page" content="home.overview" />
  <title>PicoLED UI</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'home.overview',
        label: 'Overview',
        parentId: 'root.home',
        order: 10,
        sourceModule: 'web_frontend'
      },
      {
        id: 'settings.overview',
        label: 'Settings',
        parentId: 'root.settings',
        order: 10,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/index.html',
    manifest,
    new Map([
      ['home.overview', toPublicRoute('index.html')],
      ['settings.overview', toPublicRoute('settings/index.html')]
    ])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /data-shell-settings-entry/);
  assert.match(result.html, /href="\/settings\/"/);
});


test('applyShellHtmlTransform stamps shell page policy for phone bottom-nav versus More destinations', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.overview" />
  <title>PicoLED Settings</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    roots: [
      { id: 'root.home', destinationId: 'home', label: 'Home', order: 10, shellArea: 'primary', phoneNav: 'bottom' },
      { id: 'root.settings', destinationId: 'settings', label: 'Settings', order: 20, shellArea: 'settings', phoneNav: 'more' },
      { id: 'root.tools', destinationId: 'tools', label: 'Tools', order: 30, shellArea: 'primary', phoneNav: 'more' }
    ],
    entries: [
      {
        id: 'home.overview',
        label: 'Overview',
        parentId: 'root.home',
        order: 10,
        sourceModule: 'web_frontend'
      },
      {
        id: 'settings.overview',
        label: 'Settings',
        parentId: 'root.settings',
        order: 10,
        sourceModule: 'shell'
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

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/settings/index.html',
    manifest,
    new Map([
      ['home.overview', toPublicRoute('index.html')],
      ['settings.overview', toPublicRoute('settings/index.html')],
      ['tools.render_stream', toPublicRoute('tools/render-stream/index.html')]
    ])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /data-shell-phone-nav-placement="more"/);
  assert.match(result.html, /data-shell-page-title="PicoLED Settings"/);
  assert.match(result.html, /data-shell-phone-bottom-destinations="home"/);
  assert.match(result.html, /data-shell-phone-more-destinations="settings tools"/);
  assert.match(result.html, /data-shell-destination-id="settings"/);
  assert.match(result.html, /data-shell-destination-id="tools"/);
  assert.match(result.html, /aria-controls="picoled-shell-phone-more-surface"/);
});


test('applyShellHtmlTransform fails when a shell destination has no landing route', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.home" />
  <meta name="picoled:current-page" content="home.overview" />
  <title>PicoLED UI</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    roots: [
      { id: 'root.home', destinationId: 'home', label: 'Home', order: 10, shellArea: 'primary', phoneNav: 'bottom' },
      { id: 'root.tools', destinationId: 'tools', label: 'Tools', order: 30, shellArea: 'primary', phoneNav: 'more' }
    ],
    entries: [
      {
        id: 'home.overview',
        label: 'Overview',
        parentId: 'root.home',
        order: 10,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/index.html',
    manifest,
    new Map([['home.overview', toPublicRoute('index.html')]])
  );

  assert.deepEqual(result.errors.map((error) => error.code), ['missing-root-route']);
});


test('applyShellHtmlTransform lets pages override shell title separately from the document title', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:shell-title" content="Control Center" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.overview" />
  <title>PicoLED Settings</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'settings.overview',
        label: 'Settings',
        parentId: 'root.settings',
        order: 10,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/settings/index.html',
    manifest,
    new Map([['settings.overview', toPublicRoute('settings/index.html')]])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /<title>PicoLED Settings<\/title>/);
  assert.match(result.html, /<h1 class="picoled-shell__title">Control Center<\/h1>/);
  assert.doesNotMatch(result.html, /picoled-shell__eyebrow/);
});


test('applyShellHtmlTransform calculates a fallback title when the page provides none', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.outputs" />
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'settings.outputs',
        label: 'Outputs',
        parentId: 'root.settings',
        order: 10,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/settings/outputs/index.html',
    manifest,
    new Map([['settings.outputs', toPublicRoute('settings/outputs/index.html')]])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /<title>Web Frontend Settings Outputs<\/title>/);
  assert.match(result.html, /<h1 class="picoled-shell__title">Web Frontend Settings Outputs<\/h1>/);
  assert.match(result.html, /data-shell-default-icon="shooting-star"/);
  assert.match(result.html, /rel="icon"/);
  assert.match(result.html, /%F0%9F%8C%A0/);
});


test('applyShellHtmlTransform preserves a page-provided icon instead of injecting the default icon', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.home" />
  <meta name="picoled:current-page" content="home.overview" />
  <title>PicoLED Home</title>
  <link rel="icon" href="/custom.ico" />
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'home.overview',
        label: 'Overview',
        parentId: 'root.home',
        order: 10,
        sourceModule: 'web_frontend'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'modules/web_frontend/web/index.html',
    manifest,
    new Map([['home.overview', toPublicRoute('index.html')]])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /<link rel="icon" href="\/custom\.ico">/);
  assert.doesNotMatch(result.html, /data-shell-default-icon="shooting-star"/);
});


test('applyShellHtmlTransform renders a shell-owned settings overview from registered module settings pages', () => {
  const html = `<!doctype html>
<html lang="en">
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.overview" />
  <title>PicoLED Settings</title>
</head>
<body>
  <main id="app" data-shell-slot="page"></main>
</body>
</html>`;

  const manifest = {
    entries: [
      {
        id: 'settings.overview',
        label: 'Settings',
        parentId: 'root.settings',
        order: 10,
        sourceModule: 'shell'
      },
      {
        id: 'settings.device',
        label: 'Device',
        parentId: 'root.settings',
        order: 20,
        sourceModule: 'web_frontend'
      },
      {
        id: 'settings.palette.catalog',
        label: 'Palette Catalog',
        parentId: 'settings.device',
        order: 30,
        sourceModule: 'effects_core'
      }
    ]
  };

  const result = applyShellHtmlTransform(
    html,
    'web/build-generated/shell-pages/settings/index.html',
    manifest,
    new Map([
      ['settings.overview', toPublicRoute('settings/index.html')],
      ['settings.device', toPublicRoute('settings/device/index.html')],
      ['settings.palette.catalog', toPublicRoute('settings/palettes/index.html')]
    ])
  );

  assert.equal(result.errors.length, 0);
  assert.match(result.html, /Available settings pages/);
  assert.match(result.html, /This shell-owned page is generated from the settings routes contributed by enabled modules\./);
  assert.match(result.html, /href="\/settings\/device\/"/);
  assert.match(result.html, /href="\/settings\/palettes\/"/);
  assert.doesNotMatch(result.html, /<p class="eyebrow">Settings<\/p>/);
  assert.match(result.html, /Web Frontend/);
  assert.match(result.html, /Effects Core/);
  assert.match(result.html, /Device/);
});