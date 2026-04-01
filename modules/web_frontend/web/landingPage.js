import '@shell/styles.css';
import '@modules/web_frontend/landingPage.css';
import { readShellContext } from '@shell/shellRuntime.js';

const context = readShellContext(document);
const root = context?.pageRoot ?? document.querySelector('[data-shell-slot="page"]');

if (root)
{
  root.setAttribute('data-page-enhanced', 'true');
}