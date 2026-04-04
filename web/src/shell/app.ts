import { createApi, type ApiClient } from '../api';
import { commitBrightness, hydrateChrome, refreshChrome, stopChromeRefreshPolling, toggleGlobalPower, type ShellActionEnvironment } from './actions';
import { connectDockHost, type CompactDockHost } from './components/compactDock';
import { connectGlobalLightControlsHost, type GlobalLightControlsHost } from './components/globalLightControls';
import { bindShellFrameController, bindShellNavigation, resolveShellArea, syncResponsiveState } from './components/navigationController';
import { connectNotificationsHost, type ShellNotificationsHost } from './components/notifications';
import { getState, registerRenderCallback, resetState, setState } from './state';
import { renderShellView } from './view';

function getMetaContent(name: string, documentRef: Document): string
{
    return documentRef.querySelector(`meta[name="${name}"]`)?.getAttribute('content') ?? '';
}

function findElement<TElement extends Element>(documentRef: Document, selector: string): TElement | null
{
    const element = documentRef.querySelector(selector);
    return element instanceof Element ? element as TElement : null;
}

export class ShellApp implements ShellActionEnvironment
{
    readonly documentRef: Document;
    readonly windowRef: Window;
    readonly shellTemplate: string;
    readonly navRoot: string;
    readonly currentPage: string;
    readonly navLabel: string;
    readonly shellArea: string;
    readonly shellRoot: HTMLElement;
    readonly pageRoot: HTMLElement;
    readonly navigationRoot: HTMLElement;
    readonly phoneMoreNavigation: HTMLElement | null;
    readonly titleElement: HTMLElement | null;
    readonly compactSummary: HTMLElement | null;
    readonly settingsEntry: HTMLAnchorElement | null;
    readonly navigationToggle: HTMLButtonElement | null;
    readonly navigationDismiss: HTMLButtonElement | null;
    readonly statusGroup: HTMLElement | null;
    readonly connectionState: HTMLElement | null;
    readonly runtimeHealth: HTMLElement | null;
    readonly controlAuthority: HTMLElement | null;
    readonly compactDockPanelTitle: HTMLElement | null;
    readonly globalLightControls: GlobalLightControlsHost | null;
    readonly notificationsHost: ShellNotificationsHost | null;
    readonly compactDock: CompactDockHost | null;

    api: ApiClient | null = null;

    #disposeRender: (() => void) | null = null;
    #disposeFrameController: (() => void) | null = null;

    constructor(args: {
        documentRef: Document;
        windowRef: Window;
        shellTemplate: string;
        navRoot: string;
        currentPage: string;
        navLabel: string;
        shellArea: string;
        shellRoot: HTMLElement;
        pageRoot: HTMLElement;
        navigationRoot: HTMLElement;
        phoneMoreNavigation: HTMLElement | null;
        titleElement: HTMLElement | null;
        compactSummary: HTMLElement | null;
        settingsEntry: HTMLAnchorElement | null;
        navigationToggle: HTMLButtonElement | null;
        navigationDismiss: HTMLButtonElement | null;
        statusGroup: HTMLElement | null;
        connectionState: HTMLElement | null;
        runtimeHealth: HTMLElement | null;
        controlAuthority: HTMLElement | null;
        compactDockPanelTitle: HTMLElement | null;
        globalLightControls: GlobalLightControlsHost | null;
        notificationsHost: ShellNotificationsHost | null;
        compactDock: CompactDockHost | null;
    })
    {
        this.documentRef = args.documentRef;
        this.windowRef = args.windowRef;
        this.shellTemplate = args.shellTemplate;
        this.navRoot = args.navRoot;
        this.currentPage = args.currentPage;
        this.navLabel = args.navLabel;
        this.shellArea = args.shellArea;
        this.shellRoot = args.shellRoot;
        this.pageRoot = args.pageRoot;
        this.navigationRoot = args.navigationRoot;
        this.phoneMoreNavigation = args.phoneMoreNavigation;
        this.titleElement = args.titleElement;
        this.compactSummary = args.compactSummary;
        this.settingsEntry = args.settingsEntry;
        this.navigationToggle = args.navigationToggle;
        this.navigationDismiss = args.navigationDismiss;
        this.statusGroup = args.statusGroup;
        this.connectionState = args.connectionState;
        this.runtimeHealth = args.runtimeHealth;
        this.controlAuthority = args.controlAuthority;
        this.compactDockPanelTitle = args.compactDockPanelTitle;
        this.globalLightControls = args.globalLightControls;
        this.notificationsHost = args.notificationsHost;
        this.compactDock = args.compactDock;
    }

    static fromDocument(documentRef: Document = document): ShellApp | null
    {
        const shellRoot = findElement<HTMLElement>(documentRef, '[data-shell-root]');
        const pageRoot = findElement<HTMLElement>(documentRef, '[data-shell-template-slot="page"]');
        const navigationRoot = findElement<HTMLElement>(documentRef, '[data-shell-navigation]');

        if (!shellRoot || !pageRoot || !navigationRoot || typeof window === 'undefined')
        {
            return null;
        }

        const currentPage = getMetaContent('picoled:current-page', documentRef);
        const shellTemplate = getMetaContent('picoled:shell-template', documentRef) || 'app-shell';
        const navRoot = getMetaContent('picoled:nav-root', documentRef);
        const navLabel = getMetaContent('picoled:nav-label', documentRef) || documentRef.title || 'PicoLED';
        const shellArea = resolveShellArea(currentPage);

        return new ShellApp({
            documentRef,
            windowRef: window,
            shellTemplate,
            navRoot,
            currentPage,
            navLabel,
            shellArea,
            shellRoot,
            pageRoot,
            navigationRoot,
            phoneMoreNavigation: findElement<HTMLElement>(documentRef, '[data-shell-template-slot="phone-more-navigation"]'),
            titleElement: findElement<HTMLElement>(documentRef, '[data-shell-template-slot="title"]'),
            compactSummary: findElement<HTMLElement>(documentRef, '[data-shell-compact-summary]'),
            settingsEntry: findElement<HTMLAnchorElement>(documentRef, '[data-shell-settings-entry]'),
            navigationToggle: findElement<HTMLButtonElement>(documentRef, '[data-shell-nav-toggle]'),
            navigationDismiss: findElement<HTMLButtonElement>(documentRef, '[data-shell-nav-dismiss]'),
            statusGroup: findElement<HTMLElement>(documentRef, '[data-shell-status-group]'),
            connectionState: findElement<HTMLElement>(documentRef, '[data-shell-connection-state]'),
            runtimeHealth: findElement<HTMLElement>(documentRef, '[data-shell-runtime-health]'),
            controlAuthority: findElement<HTMLElement>(documentRef, '[data-shell-control-authority]'),
            compactDockPanelTitle: findElement<HTMLElement>(documentRef, '[data-shell-dock-panel-title]'),
            globalLightControls: connectGlobalLightControlsHost(findElement<HTMLElement>(documentRef, '[data-shell-global-light-controls]')),
            notificationsHost: connectNotificationsHost(findElement<HTMLElement>(documentRef, '[data-shell-notifications="desktop"]')),
            compactDock: connectDockHost(findElement<HTMLElement>(documentRef, '[data-shell-compact-dock]')),
        });
    }

    async initialize(): Promise<ShellApp>
    {
        this.api = await createApi();

        if (this.titleElement)
        {
            this.titleElement.textContent = this.navLabel;
        }

        if (this.settingsEntry)
        {
            this.settingsEntry.href = '/settings/';
            this.settingsEntry.hidden = false;
        }

        this.#disposeRender = registerRenderCallback((state) => {
            renderShellView(this, state);
        });

        resetState({
            shellArea: this.shellArea,
            frameMode: 'closed',
            navPendingPageId: '',
        });

        syncResponsiveState(this);
        bindShellNavigation(this);
        this.#disposeFrameController = bindShellFrameController(this);

        this.globalLightControls?.setHandlers({
            onPowerToggle: () => {
                void toggleGlobalPower(this);
            },
            onBrightnessCommit: (brightness, max) => {
                void commitBrightness(this, brightness, max);
            },
        });

        this.compactDock?.setHandlers({
            onPowerToggle: () => {
                void toggleGlobalPower(this);
            },
            onBrightnessCommit: (brightness, max) => {
                void commitBrightness(this, brightness, max);
            },
            onFrameModeChange: (mode) => {
                setState({ frameMode: mode });
            },
            onClose: () => {
                setState({ frameMode: 'closed' });
            },
        });

        renderShellView(this, getState());
        await hydrateChrome(this);
        return this;
    }

    destroy(): void
    {
        this.#disposeRender?.();
        this.#disposeRender = null;
        this.#disposeFrameController?.();
        this.#disposeFrameController = null;
        stopChromeRefreshPolling(this);
    }
}