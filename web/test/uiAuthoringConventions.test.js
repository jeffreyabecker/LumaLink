import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const testDir = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(testDir, '..', '..');

function readRepoFile(relativePath)
{
  return readFileSync(path.resolve(repoRoot, relativePath), 'utf8');
}

test('app shell compact utilities keep accessible labels for icon-led actions', () => {
  const shellTemplate = readRepoFile('web/include/app-shell.html');

  assert.match(shellTemplate, /data-shell-dock-power-toggle/);
  assert.match(shellTemplate, /data-shell-dock-brightness-toggle/);
  assert.match(shellTemplate, /data-shell-dock-status-toggle/);
  assert.match(shellTemplate, /data-shell-more-toggle/);
  assert.match(shellTemplate, /aria-label="Toggle power"/);
  assert.match(shellTemplate, /aria-label="Open brightness controls"/);
  assert.match(shellTemplate, /aria-label="Open status panel"/);
  assert.match(shellTemplate, /aria-label="Open navigation menu"/);
  assert.match(shellTemplate, /<span class="picoled-shell__sr-only">Brightness<\/span>/);
  assert.match(shellTemplate, /<span class="picoled-shell__sr-only">Status<\/span>/);
  assert.match(shellTemplate, /<span class="picoled-shell__sr-only">Menu<\/span>/);
});

test('representative settings pages keep add CTAs in the primary region and expose explicit empty detail states', () => {
  const outputsPage = readRepoFile('modules/web_frontend/web/settings/outputs/index.html');
  const segmentsPage = readRepoFile('modules/web_frontend/web/settings/segments/index.html');

  assert.match(
    outputsPage,
    /<section class="outputs-summary-panel">[\s\S]*data-action="start-create"[\s\S]*<section class="outputs-editor">/
  );
  assert.match(outputsPage, /<form data-role="output-form" hidden>/);
  assert.match(outputsPage, /data-editor="empty">Select an output from the list or start a new one\.<\/div>/);

  assert.match(
    segmentsPage,
    /<div class="segments-grid">[\s\S]*data-action="start-create"[\s\S]*<section class="segments-inspector">/
  );
  assert.match(segmentsPage, /<form data-role="segment-form" hidden>/);
  assert.match(segmentsPage, /data-editor="empty">Select a segment from the library or start a new definition\.<\/div>/);
});

test('shared and representative page styles keep action groups flexible instead of rigid by default', () => {
  const shellStyles = readRepoFile('web/src/styles.css');
  const outputsStyles = readRepoFile('modules/web_frontend/web/settings/outputs/page.css');
  const palettesStyles = readRepoFile('modules/web_frontend/web/palettes/page.css');
  const segmentsStyles = readRepoFile('modules/web_frontend/web/segments/page.css');

  assert.match(shellStyles, /\.picoled-shell__control-strip,[\s\S]*flex-wrap: wrap;/);
  assert.match(shellStyles, /\.picoled-shell__control-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(outputsStyles, /\.outputs-actions,[\s\S]*\.editor-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(palettesStyles, /\.palettes-inspector-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(segmentsStyles, /\.segments-inspector-actions[\s\S]*flex-wrap: wrap;/);
});