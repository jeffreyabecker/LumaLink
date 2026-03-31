import '../../../web/src/styles.css';
import './landingPage.css';
import { readShellContext } from '../../../web/src/shellRuntime.js';

const context = readShellContext(document);
const root = context?.pageRoot ?? document.querySelector('[data-shell-slot="page"]');

if (root)
{
  root.setAttribute('data-page-enhanced', 'true');
}