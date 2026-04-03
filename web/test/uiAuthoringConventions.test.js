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

  assert.match(shellTemplate, /<picoled-global-light-controls[\s\S]*data-shell-global-light-controls>/);
  assert.match(shellTemplate, /<picoled-shell-notifications[\s\S]*data-shell-notifications="desktop">/);
  assert.match(shellTemplate, /<picoled-shell-compact-dock[\s\S]*data-shell-compact-dock>/);
  assert.match(shellTemplate, /<picoled-shell-notifications hidden data-shell-notifications="compact">/);
  assert.match(shellTemplate, /data-shell-dock-power-toggle/);
  assert.match(shellTemplate, /data-shell-dock-brightness-toggle/);
  assert.match(shellTemplate, /data-shell-dock-status-toggle/);
  assert.match(shellTemplate, /data-shell-more-toggle/);
  assert.match(shellTemplate, /aria-label="Toggle power"/);
  assert.match(shellTemplate, /aria-label="Open brightness controls"/);
  assert.match(shellTemplate, /aria-label="Open status panel"/);
  assert.match(shellTemplate, /aria-label="Open navigation menu"/);
  assert.match(shellTemplate, /title="Power"/);
  assert.match(shellTemplate, /title="Brightness"/);
  assert.match(shellTemplate, /title="Status"/);
  assert.match(shellTemplate, /title="Menu"/);
  assert.doesNotMatch(shellTemplate, /class="picoled-shell__dock-action-label" data-shell-dock-power-label/);
  assert.match(shellTemplate, /<span class="picoled-shell__sr-only">Brightness<\/span>/);
  assert.match(shellTemplate, /<span class="picoled-shell__sr-only">Status<\/span>/);
  assert.match(shellTemplate, /<span class="picoled-shell__sr-only">Menu<\/span>/);
  assert.match(shellTemplate, /class="picoled-shell__sr-only" data-shell-dock-power-label>Power<\/span>/);
  assert.doesNotMatch(shellTemplate, /data-shell-dock-panel-label/);
});

test('representative settings pages keep add CTAs in the primary region and expose explicit empty detail states', () => {
  const landingPage = readRepoFile('modules/web_frontend/web/index.html');
  const outputsPage = readRepoFile('modules/web_frontend/web/settings/outputs/index.html');
  const palettesPage = readRepoFile('modules/web_frontend/web/settings/palettes/index.html');
  const scenesPage = readRepoFile('modules/web_frontend/web/settings/scenes/index.html');
  const segmentsPage = readRepoFile('modules/web_frontend/web/settings/segments/index.html');

  assert.match(landingPage, /<section class="web-landing__hero">[\s\S]*<div class="web-landing__hero-actions">/);
  assert.match(landingPage, /<div class="web-landing__grid">[\s\S]*Launch Surfaces[\s\S]*Home Direction/);

  assert.match(
    outputsPage,
    /<section class="outputs-summary-panel">[\s\S]*data-action="start-create"[\s\S]*<section class="outputs-editor">/
  );
  assert.match(outputsPage, /<form data-role="output-form" hidden>/);
  assert.match(outputsPage, /data-editor="empty">Select an output from the list or start a new one\.<\/div>/);
  assert.match(outputsPage, />Add<\/span>/);
  assert.match(outputsPage, />Save<\/span>/);
  assert.match(outputsPage, />Open<\/span>/);
  assert.doesNotMatch(outputsPage, />Add output<|>Create output<|>Inspect or edit</);

  assert.match(
    palettesPage,
    /<section class="palettes-list">[\s\S]*data-action="start-create"[\s\S]*<section class="palettes-inspector">/
  );
  assert.match(palettesPage, /<form class="palettes-editor-form" data-role="palette-form" hidden>/);
  assert.match(palettesPage, /data-editor="empty" hidden>Select a palette from the library or start a new draft\.<\/div>/);
  assert.match(palettesPage, />Add<\/span>/);
  assert.match(palettesPage, />Save<\/span>/);
  assert.match(palettesPage, />Copy<\/span>/);
  assert.match(palettesPage, />Open<\/span>/);
  assert.doesNotMatch(palettesPage, />Add palette<|>Save palette<|>Inspect/);

  assert.match(
    scenesPage,
    /<section class="scenes-library">[\s\S]*data-action="start-create"[\s\S]*<section class="scenes-inspector">/
  );
  assert.match(scenesPage, /<form class="scenes-editor-form" data-role="scene-form" hidden>/);
  assert.match(scenesPage, /data-inspector="empty">Select a Scene from the library or start a new draft\.<\/div>/);
  assert.match(scenesPage, />Add<\/span>/);
  assert.match(scenesPage, />Save<\/span>/);
  assert.match(scenesPage, />Copy<\/span>/);
  assert.match(scenesPage, />Open<\/span>/);
  assert.doesNotMatch(scenesPage, />Add Scene<|>Save Scene<|>Inspect</);

  assert.match(
    segmentsPage,
    /<div class="segments-grid">[\s\S]*data-action="start-create"[\s\S]*<section class="segments-inspector">/
  );
  assert.match(segmentsPage, /<form data-role="segment-form" hidden>/);
  assert.match(segmentsPage, /data-editor="empty">Select a segment from the library or start a new definition\.<\/div>/);
  assert.match(segmentsPage, />Add<\/span>/);
  assert.match(segmentsPage, />Save<\/span>/);
  assert.match(segmentsPage, />Copy<\/span>/);
  assert.match(segmentsPage, />Open<\/span>/);
  assert.doesNotMatch(segmentsPage, />Add segment<|>Inspect segment definition<|>Inspect<\/span>/);
});

test('shared and representative page styles keep action groups flexible instead of rigid by default', () => {
  const shellStyles = readRepoFile('web/src/styles.css');
  const landingStyles = readRepoFile('modules/web_frontend/web/landingPage.css');
  const outputsStyles = readRepoFile('modules/web_frontend/web/settings/outputs/page.css');
  const scenesStyles = readRepoFile('modules/web_frontend/web/scenes/page.css');
  const palettesStyles = readRepoFile('modules/web_frontend/web/palettes/page.css');
  const segmentsStyles = readRepoFile('modules/web_frontend/web/segments/page.css');

  assert.match(shellStyles, /\.picoled-shell__control-strip,[\s\S]*flex-wrap: wrap;/);
  assert.match(shellStyles, /\.picoled-shell__control-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(shellStyles, /\.picoled-shell__dock[\s\S]*flex-wrap: wrap;/);
  assert.match(shellStyles, /\.picoled-shell__destination-list--bottom[\s\S]*flex-wrap: wrap;/);
  assert.match(landingStyles, /\.web-landing__hero-actions,[\s\S]*\.web-landing__pill-row[\s\S]*flex-wrap: wrap;/);
  assert.match(outputsStyles, /\.outputs-actions,[\s\S]*\.editor-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(outputsStyles, /\.outputs-section-header[\s\S]*flex-wrap: wrap;/);
  assert.match(scenesStyles, /\.scenes-toolbar,[\s\S]*\.scenes-card-chips[\s\S]*flex-wrap: wrap;/);
  assert.doesNotMatch(scenesStyles, /@media \(max-width: 720px\)[\s\S]*flex-direction: column/);
  assert.match(palettesStyles, /\.palettes-inspector-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(palettesStyles, /\.palettes-card-chips[\s\S]*flex-wrap: wrap;/);
  assert.doesNotMatch(palettesStyles, /@media \(max-width: 720px\)[\s\S]*flex-direction: column/);
  assert.doesNotMatch(palettesStyles, /@media \(max-width: 720px\)[\s\S]*width: 100%/);
  assert.match(segmentsStyles, /\.segments-inspector-actions[\s\S]*flex-wrap: wrap;/);
  assert.match(segmentsStyles, /\.segments-card-topline[\s\S]*flex-wrap: wrap;/);
  assert.doesNotMatch(segmentsStyles, /@media \(max-width: 720px\)[\s\S]*flex-direction: column/);
  assert.doesNotMatch(segmentsStyles, /@media \(max-width: 720px\)[\s\S]*width: 100%/);
});