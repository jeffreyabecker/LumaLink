import { effectScope, nextTick } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';

class MockMediaQueryList implements MediaQueryList
{
    readonly media: string;
    readonly onchange: ((this: MediaQueryList, event: MediaQueryListEvent) => void) | null = null;
    matches: boolean;

    #listeners = new Set<(event: MediaQueryListEvent) => void>();

    constructor(media: string, matches: boolean)
    {
        this.media = media;
        this.matches = matches;
    }

    addEventListener(_type: string, listener: (event: MediaQueryListEvent) => void)
    {
        this.#listeners.add(listener);
    }

    removeEventListener(_type: string, listener: (event: MediaQueryListEvent) => void)
    {
        this.#listeners.delete(listener);
    }

    addListener(listener: (event: MediaQueryListEvent) => void)
    {
        this.#listeners.add(listener);
    }

    removeListener(listener: (event: MediaQueryListEvent) => void)
    {
        this.#listeners.delete(listener);
    }

    dispatchEvent(_event: Event)
    {
        return true;
    }

    setMatches(nextMatches: boolean)
    {
        this.matches = nextMatches;
        const event = { matches: nextMatches, media: this.media } as MediaQueryListEvent;
        for (const listener of this.#listeners)
        {
            listener(event);
        }
    }
}

function installMatchMedia(initialBreakpoint: 'phone' | 'tablet' | 'desktop')
{
    const registry = new Map<string, MockMediaQueryList>([
        ['(max-width: 720px)', new MockMediaQueryList('(max-width: 720px)', initialBreakpoint === 'phone')],
        ['(min-width: 721px) and (max-width: 1024px)', new MockMediaQueryList('(min-width: 721px) and (max-width: 1024px)', initialBreakpoint === 'tablet')],
        ['(min-width: 1025px)', new MockMediaQueryList('(min-width: 1025px)', initialBreakpoint === 'desktop')],
    ]);

    vi.stubGlobal('window', {
        matchMedia(query: string)
        {
            const queryList = registry.get(query);
            if (!queryList)
            {
                throw new Error(`Unexpected media query: ${query}`);
            }

            return queryList;
        },
    });

    return registry;
}

afterEach(() => {
    vi.unstubAllGlobals();
    vi.resetModules();
});

describe('useBreakpoint', () => {
    it('returns the active breakpoint on mount', async () => {
        installMatchMedia('tablet');
        const { useBreakpoint } = await import('./useBreakpoint');

        const scope = effectScope();
        const breakpoint = scope.run(() => useBreakpoint());

        expect(breakpoint?.current.value).toBe('tablet');
        expect(breakpoint?.isTablet.value).toBe(true);

        scope.stop();
    });

    it('updates reactively and fires the auto-close callback on breakpoint change', async () => {
        const registry = installMatchMedia('desktop');
        const { useBreakpoint } = await import('./useBreakpoint');
        const onAutoClose = vi.fn();

        const scope = effectScope();
        const breakpoint = scope.run(() => useBreakpoint({ onAutoClose }));

        registry.get('(min-width: 1025px)')?.setMatches(false);
        registry.get('(max-width: 720px)')?.setMatches(true);
        await nextTick();

        expect(breakpoint?.current.value).toBe('phone');
        expect(breakpoint?.isPhone.value).toBe(true);
        expect(onAutoClose).toHaveBeenCalledTimes(1);

        scope.stop();
    });
});