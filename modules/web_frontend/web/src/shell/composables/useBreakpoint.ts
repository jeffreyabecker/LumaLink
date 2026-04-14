import { computed, onScopeDispose, readonly, ref, watch } from 'vue';

export type ShellBreakpoint = 'phone' | 'tablet' | 'desktop';

export interface UseBreakpointOptions
{
    onChange?: (next: ShellBreakpoint, previous: ShellBreakpoint) => void;
    onAutoClose?: () => void;
}

type MediaQueryListener = (event: MediaQueryListEvent) => void;

const PhoneQuery = '(max-width: 720px)';
const TabletQuery = '(min-width: 721px) and (max-width: 1024px)';
const DesktopQuery = '(min-width: 1025px)';

function getWindowRef(): Window | null
{
    return typeof window === 'undefined' ? null : window;
}

function resolveBreakpoint(
    phoneQueryList: MediaQueryList | null,
    tabletQueryList: MediaQueryList | null,
    desktopQueryList: MediaQueryList | null,
): ShellBreakpoint
{
    if (phoneQueryList?.matches)
    {
        return 'phone';
    }

    if (tabletQueryList?.matches)
    {
        return 'tablet';
    }

    if (desktopQueryList?.matches)
    {
        return 'desktop';
    }

    return 'desktop';
}

function observeMediaQueryList(mediaQueryList: MediaQueryList, listener: MediaQueryListener): () => void
{
    if (typeof mediaQueryList.addEventListener === 'function')
    {
        mediaQueryList.addEventListener('change', listener);
        return () => mediaQueryList.removeEventListener('change', listener);
    }

    mediaQueryList.addListener(listener);
    return () => mediaQueryList.removeListener(listener);
}

export function useBreakpoint(options: UseBreakpointOptions = {})
{
    const windowRef = getWindowRef();
    const phoneQueryList = windowRef?.matchMedia?.(PhoneQuery) ?? null;
    const tabletQueryList = windowRef?.matchMedia?.(TabletQuery) ?? null;
    const desktopQueryList = windowRef?.matchMedia?.(DesktopQuery) ?? null;
    const current = ref<ShellBreakpoint>(resolveBreakpoint(phoneQueryList, tabletQueryList, desktopQueryList));

    const syncBreakpoint = () => {
        current.value = resolveBreakpoint(phoneQueryList, tabletQueryList, desktopQueryList);
    };

    const disposers = [phoneQueryList, tabletQueryList, desktopQueryList]
        .filter((queryList): queryList is MediaQueryList => queryList !== null)
        .map((queryList) => observeMediaQueryList(queryList, syncBreakpoint));

    const stopWatch = watch(current, (next, previous) => {
        if (next === previous)
        {
            return;
        }

        options.onChange?.(next, previous);
        options.onAutoClose?.();
    });

    onScopeDispose(() => {
        stopWatch();
        for (const dispose of disposers)
        {
            dispose();
        }
    });

    return {
        current: readonly(current),
        isPhone: computed(() => current.value === 'phone'),
        isTablet: computed(() => current.value === 'tablet'),
        isDesktop: computed(() => current.value === 'desktop'),
    };
}