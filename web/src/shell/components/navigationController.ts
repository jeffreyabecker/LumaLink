import { getState, setState, type ShellBreakpoint, type ShellFrameMode } from '../state';
import type { ShellApp } from '../app';

const PhoneMaxWidth = 720;
const TabletMaxWidth = 1024;

export function normalizeFrameMode(value: string | null | undefined): ShellFrameMode
{
    return value === 'nav' || value === 'brightness' || value === 'status' ? value : 'closed';
}

export function resolveShellArea(currentPage: string): string
{
    const area = String(currentPage || '').split('.')[0] || 'unknown';
    return area;
}

export function resolveBreakpoint(windowRef: Window): ShellBreakpoint
{
    if (windowRef.innerWidth <= PhoneMaxWidth)
    {
        return 'phone';
    }

    if (windowRef.innerWidth <= TabletMaxWidth)
    {
        return 'tablet';
    }

    return 'desktop';
}

export function syncResponsiveState(app: ShellApp): void
{
    const breakpoint = resolveBreakpoint(app.windowRef);
    const currentFrameMode = getState().frameMode;
    setState({
        breakpoint,
        shellArea: app.shellArea,
        phoneNavPlacement: breakpoint === 'phone' ? 'more' : 'none',
        statusDensity: breakpoint === 'phone' ? 'compact' : 'full',
        frameMode: breakpoint === 'desktop' && currentFrameMode === 'nav' ? 'closed' : currentFrameMode,
    });
}

export function bindShellNavigation(app: ShellApp): void
{
    const links = Array.from(app.navigationRoot.querySelectorAll('a[href]'));

    for (const link of links)
    {
        link.classList.add('picoled-shell__nav-link');
        const pageId = link.getAttribute('data-nav-id') ?? '';

        link.addEventListener('click', () => {
            setState({
                navPendingPageId: pageId,
                frameMode: 'closed',
            });
        });
    }
}

export function bindShellFrameController(app: ShellApp): () => void
{
    const closeFrame = () => {
        setState({ frameMode: 'closed' });
    };

    app.navigationToggle?.addEventListener('click', () => {
        const nextMode = getState().frameMode === 'nav' ? 'closed' : 'nav';
        setState({ frameMode: nextMode });
    });

    app.navigationDismiss?.addEventListener('click', closeFrame);

    const onKeyDown = (event: KeyboardEvent) => {
        if (event.key === 'Escape' && getState().frameMode !== 'closed')
        {
            closeFrame();
        }
    };

    const onResize = () => {
        syncResponsiveState(app);
    };

    app.windowRef.addEventListener('keydown', onKeyDown);
    app.windowRef.addEventListener('resize', onResize);

    return () => {
        app.windowRef.removeEventListener('keydown', onKeyDown);
        app.windowRef.removeEventListener('resize', onResize);
    };
}