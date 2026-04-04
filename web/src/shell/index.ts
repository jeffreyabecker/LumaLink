import '../styles.css';

import { ShellApp } from './app';

export { ShellApp } from './app';

export function enhance(documentRef = document)
{
  const app = ShellApp.fromDocument(documentRef);
  if (!app)
  {
    return null;
  }

  return app.initialize();
}

if (typeof document !== 'undefined')
{
  enhance(document);
}