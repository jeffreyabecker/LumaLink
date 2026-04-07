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

function createStorage()
{
    const values = new Map<string, string>();
    return {
        get length()
        {
            return values.size;
        },
        getItem(key: string)
        {
            return values.get(key) ?? null;
        },
        clear()
        {
            values.clear();
        },
        key(index: number)
        {
            return [...values.keys()][index] ?? null;
        },
        setItem(key: string, value: string)
        {
            values.set(key, value);
        },
        removeItem(key: string)
        {
            values.delete(key);
        },
    } satisfies Storage;
}

function installDomEnvironment(initialBreakpoint: 'phone' | 'tablet' | 'desktop' = 'desktop')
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
    vi.stubGlobal('document', {
        querySelector(selector: string)
        {
            if (selector === 'meta[name="lumalink:current-page"]')
            {
                return {
                    getAttribute(attribute: string)
                    {
                        return attribute === 'content' ? 'home' : null;
                    },
                };
            }

            if (selector === 'meta[name="lumalink:nav-root"]')
            {
                return {
                    getAttribute(attribute: string)
                    {
                        return attribute === 'content' ? 'root.home' : null;
                    },
                };
            }

            return null;
        },
    });
    vi.stubGlobal('sessionStorage', createStorage());

    return registry;
}

async function flushMicrotasks()
{
    await Promise.resolve();
    await Promise.resolve();
    await nextTick();
}

afterEach(() => {
    vi.useRealTimers();
    vi.unstubAllGlobals();
    vi.resetModules();
});

describe('useShellState', () => {
    it('hydrates runtime and global light state into a healthy shell summary', async () => {
        installDomEnvironment('desktop');
        const api = {
            getSystemRuntimeStatus: vi.fn(async () => ({
                schemaVersion: 1,
                stateVersion: 3,
                lifecycleState: 'running',
                ready: true,
                degraded: false,
                millisecondsPerTick: 25,
                degradedReasons: [],
            })),
            getSystemGlobalLight: vi.fn(async () => ({
                schemaVersion: 1,
                stateVersion: 5,
                power: 'on',
                brightness: 128,
                brightnessRange: { min: 0, max: 255 },
            })),
            setSystemGlobalLightPower: vi.fn(),
            setSystemGlobalBrightness: vi.fn(),
        };

        vi.doMock('@src/api', () => ({
            createApi: vi.fn(async () => api),
        }));

        const { resetShellStateForTests, useShellState } = await import('./useShellState');
        resetShellStateForTests();
        const scope = effectScope();
        const shellState = scope.run(() => useShellState());
        await flushMicrotasks();

        expect(shellState?.connectionLabel.value).toBe('Connected');
        expect(shellState?.runtimeLabel.value).toBe('Runtime ready');
        expect(shellState?.statusLevel.value).toBe('healthy');
        expect(shellState?.statusSummary.value).toContain('Ready · Power on');

        scope.stop();
    });

    it('marks the shell stale after the freshness timeout elapses', async () => {
        vi.useFakeTimers();
        installDomEnvironment('desktop');
        let runtimeCallCount = 0;
        let globalLightCallCount = 0;
        const api = {
            getSystemRuntimeStatus: vi.fn(async () => {
                runtimeCallCount += 1;
                if (runtimeCallCount > 1)
                {
                    throw new Error('runtime offline');
                }

                return {
                    schemaVersion: 1,
                    stateVersion: 3,
                    lifecycleState: 'running',
                    ready: true,
                    degraded: false,
                    millisecondsPerTick: 25,
                    degradedReasons: [],
                };
            }),
            getSystemGlobalLight: vi.fn(async () => {
                globalLightCallCount += 1;
                if (globalLightCallCount > 1)
                {
                    throw new Error('light offline');
                }

                return {
                    schemaVersion: 1,
                    stateVersion: 5,
                    power: 'off',
                    brightness: 0,
                    brightnessRange: { min: 0, max: 255 },
                };
            }),
            setSystemGlobalLightPower: vi.fn(),
            setSystemGlobalBrightness: vi.fn(),
        };

        vi.doMock('@src/api', () => ({
            createApi: vi.fn(async () => api),
        }));

        const { resetShellStateForTests, useShellState } = await import('./useShellState');
        resetShellStateForTests();
        const scope = effectScope();
        const shellState = scope.run(() => useShellState());
        await flushMicrotasks();

        vi.advanceTimersByTime(15_000);
        await flushMicrotasks();

        expect(shellState?.freshnessLevel.value).toBe('stale');
        expect(shellState?.freshnessSummary.value).toBe('Shell state may be stale');

        scope.stop();
    });

    it('surfaces override warnings when global light refresh falls back to cache', async () => {
        vi.useFakeTimers();
        const storage = createStorage();
        storage.setItem('lumalink:shell:global-light:v1', JSON.stringify({
            snapshot: {
                schemaVersion: 1,
                stateVersion: 8,
                power: 'on',
                brightness: 64,
                brightnessRange: { min: 0, max: 255 },
            },
            expiresAt: Date.now() + 30_000,
        }));

        installDomEnvironment('phone');
        vi.stubGlobal('sessionStorage', storage);

        const api = {
            getSystemRuntimeStatus: vi.fn(async () => ({
                schemaVersion: 1,
                stateVersion: 3,
                lifecycleState: 'running',
                ready: true,
                degraded: false,
                millisecondsPerTick: 25,
                degradedReasons: [],
            })),
            getSystemGlobalLight: vi.fn(async () => {
                throw new Error('offline');
            }),
            setSystemGlobalLightPower: vi.fn(),
            setSystemGlobalBrightness: vi.fn(),
        };

        vi.doMock('@src/api', () => ({
            createApi: vi.fn(async () => api),
        }));

        const { resetShellStateForTests, useShellState } = await import('./useShellState');
        resetShellStateForTests();
        const scope = effectScope();
        const shellState = scope.run(() => useShellState());
        await flushMicrotasks();

        expect(shellState?.overrideVisible.value).toBe(true);
        expect(shellState?.overrideTone.value).toBe('warning');
        expect(shellState?.overrideSummary.value).toBe('Global controls unavailable');
        expect(shellState?.statusDensity.value).toBe('compact');

        scope.stop();
    });
});