import '../styles.css';

import './components/globalLightControls';
import './components/notifications';
import './components/compactDock';

import { ShellApp } from './app';

export { ShellApp } from './app';

export async function enhance(documentRef: Document = document): Promise<ShellApp | null>
{
    const app = ShellApp.fromDocument(documentRef);
    if (!app)
    {
        return null;
    }

    await app.initialize();
    return app;
}

if (typeof document !== 'undefined')
{
    void enhance(document);
}