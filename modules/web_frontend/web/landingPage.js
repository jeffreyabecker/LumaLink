import '@shell/styles.css';
import '@modules/web_frontend/landingPage.css';

const root = document.querySelector('[data-shell-slot="page"]');

if (root)
{
  root.setAttribute('data-page-enhanced', 'true');
  root.classList.add('web-landing-root');
}