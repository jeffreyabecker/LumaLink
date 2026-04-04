import type { ShellApp } from './app';
import type { ShellState } from './state';
import { normalizeFrameMode } from './components/navigationController';

function formatBrightnessPercent(brightness: number, max: number): string
{
    if (!Number.isFinite(brightness) || !Number.isFinite(max) || max <= 0)
    {
        return '0%';
    }

    return `${Math.round((brightness / max) * 100)}%`;
}

function setText(element: Element | null | undefined, value: string): void
{
    if (element instanceof HTMLElement)
    {
        element.textContent = value;
    }
}

function setHidden(element: Element | null | undefined, hidden: boolean): void
{
    if (element instanceof HTMLElement)
    {
        element.hidden = hidden;
    }
}

function setTone(element: Element | null | undefined, tone: string): void
{
    if (element instanceof HTMLElement)
    {
        element.setAttribute('data-tone', tone);
    }
}

function resolveStatusLevel(state: ShellState): ShellState['statusLevel']
{
    if (state.connectionTone === 'danger' || state.runtimeTone === 'danger' || state.overrideTone === 'danger')
    {
        return 'critical';
    }

    if (state.overrideVisible || state.connectionTone === 'warning' || state.runtimeTone === 'warning')
    {
        return 'warning';
    }

    if (state.connectionTone === 'loading' || state.runtimeTone === 'loading')
    {
        return 'loading';
    }

    return 'healthy';
}

function resolveStatusSummary(state: ShellState): string
{
    if (resolveStatusLevel(state) === 'healthy')
    {
        if (state.power === 'on')
        {
            return `Ready · Power on · ${formatBrightnessPercent(state.brightness, state.brightnessMax)}`;
        }

        if (state.power === 'off')
        {
            return `Ready · Power off · ${formatBrightnessPercent(state.brightness, state.brightnessMax)}`;
        }

        return 'Ready';
    }

    return [state.connectionLabel, state.runtimeLabel, state.overrideSummary]
        .filter((value) => value.length > 0)
        .join(' · ');
}

function resolveCompactSummary(state: ShellState): string
{
    const brightnessText = formatBrightnessPercent(state.brightness, state.brightnessMax);
    const powerSummary = state.power === 'on'
        ? `On ${brightnessText}`
        : state.power === 'off'
            ? `Off ${brightnessText}`
            : 'Light unavailable';

    return [state.connectionLabel, state.runtimeLabel, state.overrideSummary, powerSummary]
        .filter((value) => value.length > 0)
        .join(' · ');
}

function renderFrameState(app: ShellApp, state: ShellState): void
{
    const frameMode = normalizeFrameMode(state.frameMode);
    const isBrightness = frameMode === 'brightness';
    const isStatus = frameMode === 'status';

    app.shellRoot.setAttribute('data-shell-frame-mode', frameMode);
    app.navigationToggle?.setAttribute('aria-expanded', frameMode === 'nav' ? 'true' : 'false');
    app.compactDock?.setFrameMode(frameMode);

    if (app.navigationRoot instanceof HTMLElement)
    {
        app.navigationRoot.setAttribute('aria-hidden', frameMode === 'nav' ? 'false' : 'true');
    }

    if (app.navigationDismiss instanceof HTMLElement)
    {
        app.navigationDismiss.hidden = state.breakpoint !== 'phone' || frameMode !== 'nav';
    }

    if (app.phoneMoreNavigation instanceof HTMLElement)
    {
        app.phoneMoreNavigation.hidden = true;
    }

    if (app.compactDockPanelTitle instanceof HTMLElement)
    {
        app.compactDockPanelTitle.textContent = isBrightness ? 'Brightness' : isStatus ? 'Status' : 'Menu';
    }
}

function renderNavigationState(app: ShellApp, state: ShellState): void
{
    const navLinks = Array.from(app.navigationRoot.querySelectorAll('a[href]'));

    for (const link of navLinks)
    {
        const pageId = link.getAttribute('data-nav-id') ?? '';
        const isCurrent = pageId === app.currentPage;
        const isPending = pageId !== '' && pageId === state.navPendingPageId;

        link.classList.toggle('is-current', isCurrent);
        link.classList.toggle('is-pending', isPending);

        if (isCurrent)
        {
            link.setAttribute('aria-current', 'page');
        }
        else
        {
            link.removeAttribute('aria-current');
        }
    }

    if (state.navPendingPageId)
    {
        app.shellRoot.setAttribute('data-shell-nav-pending', state.navPendingPageId);
        app.pageRoot.setAttribute('aria-busy', 'true');
    }
    else
    {
        app.shellRoot.removeAttribute('data-shell-nav-pending');
        app.pageRoot.removeAttribute('aria-busy');
    }

    app.compactDock?.setMoreCurrent(state.phoneNavPlacement === 'more');
}

function renderResponsiveState(app: ShellApp, state: ShellState): void
{
    app.shellRoot.setAttribute('data-shell-breakpoint', state.breakpoint);
    app.shellRoot.setAttribute('data-shell-area', state.shellArea);
    app.shellRoot.setAttribute('data-shell-phone-nav-placement', state.phoneNavPlacement);
    app.shellRoot.setAttribute('data-shell-status-density', state.statusDensity);
    app.documentRef.documentElement.setAttribute('data-shell-breakpoint', state.breakpoint);
    app.documentRef.documentElement.setAttribute('data-shell-area', state.shellArea);
    app.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', state.phoneNavPlacement);
    app.documentRef.documentElement.setAttribute('data-shell-status-density', state.statusDensity);
}

function renderChromeState(app: ShellApp, inputState: ShellState): void
{
    const state: ShellState = {
        ...inputState,
        statusLevel: resolveStatusLevel(inputState),
        statusSummary: resolveStatusSummary(inputState),
    };

    const compactSummary = resolveCompactSummary(state);
    const showConnection = state.statusLevel !== 'healthy' || state.connectionTone !== 'success';
    const showRuntime = state.statusLevel !== 'healthy' || state.runtimeTone !== 'success';
    const showAuthority = state.statusLevel !== 'healthy' || state.overrideVisible;
    const hasStatusSummary = state.statusLevel === 'healthy' && state.statusDensity !== 'compact' && state.statusSummary.length > 0;
    const showStatusGroup = hasStatusSummary || showConnection || showRuntime || showAuthority;

    setText(app.connectionState, state.connectionLabel);
    setTone(app.connectionState, state.connectionTone);
    setHidden(app.connectionState, !showConnection);
    setText(app.runtimeHealth, state.runtimeLabel);
    setTone(app.runtimeHealth, state.runtimeTone);
    setHidden(app.runtimeHealth, !showRuntime);
    setText(app.controlAuthority, state.overrideSummary);
    setTone(app.controlAuthority, state.overrideVisible ? state.overrideTone : 'success');
    setHidden(app.controlAuthority, !showAuthority);

    setText(app.compactSummary, compactSummary);
    setHidden(app.compactSummary, false);
    setHidden(app.statusGroup, !showStatusGroup);

    app.shellRoot.setAttribute('data-shell-status-level', state.statusLevel);
    app.shellRoot.setAttribute('data-shell-freshness-level', state.freshnessLevel);
    app.shellRoot.setAttribute('data-shell-status-summary', state.statusSummary);
    app.shellRoot.setAttribute('data-shell-has-status-summary', hasStatusSummary ? 'true' : 'false');

    app.globalLightControls?.applyState(state);
    app.notificationsHost?.setNotifications(state.notifications);
    app.compactDock?.applyState(state, state.notifications);
}

export function renderShellView(app: ShellApp, state: ShellState): void
{
    app.shellRoot.setAttribute('data-shell-enhanced', 'true');
    app.documentRef.documentElement.setAttribute('data-shell-template', app.shellTemplate);
    app.documentRef.documentElement.setAttribute('data-current-page', app.currentPage);

    renderResponsiveState(app, state);
    renderFrameState(app, state);
    renderNavigationState(app, state);
    renderChromeState(app, state);
}