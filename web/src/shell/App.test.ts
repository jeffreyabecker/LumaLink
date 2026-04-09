import { mount } from '@vue/test-utils';
import { defineComponent, markRaw, ref } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { createMemoryHistory, createRouter } from 'vue-router';

const shellStateMock = {
  breakpoint: ref<'desktop' | 'tablet' | 'phone'>('desktop'),
  isPhone: ref(false),
  isTablet: ref(false),
  isDesktop: ref(true),
  connectionLabel: ref('Connected'),
  connectionTone: ref<'success' | 'warning' | 'danger' | 'loading'>('success'),
  runtimeLabel: ref('Runtime ready'),
  runtimeTone: ref<'success' | 'warning' | 'danger' | 'loading'>('success'),
  runtimeLifecycleState: ref('running'),
  statusLevel: ref<'loading' | 'healthy' | 'warning' | 'critical'>('healthy'),
  statusSummary: ref('Ready · Power on · 50%'),
  statusDensity: ref<'full' | 'compact'>('full'),
  freshnessLevel: ref<'fresh' | 'stale'>('fresh'),
  freshnessSummary: ref('Shell state live'),
  overrideVisible: ref(false),
  overrideTone: ref<'success' | 'warning' | 'danger' | 'loading'>('success'),
  overrideSummary: ref('Local control active'),
  frameMode: ref<'closed' | 'nav' | 'brightness' | 'status'>('closed'),
  shellArea: ref('primary'),
  currentPage: ref('home'),
  navRoot: ref('root.home'),
  power: ref<'on' | 'off' | 'unknown'>('on'),
  powerControlEnabled: ref(false),
  brightness: ref(128),
  brightnessRange: ref({ min: 0, max: 255 }),
  brightnessEnabled: ref(true),
  globalLightLoading: ref(false),
  notifications: ref([] as Array<{ id: number; tone: 'success' | 'warning' | 'danger' | 'loading'; message: string }>),
  refresh: vi.fn(async () => undefined),
  refreshRuntime: vi.fn(async () => ({
    schemaVersion: 1,
    stateVersion: 1,
    lifecycleState: 'running',
    ready: true,
    degraded: false,
    millisecondsPerTick: 25,
    degradedReasons: [],
  })),
  setPower: vi.fn(async () => undefined),
  setBrightness: vi.fn(async () => undefined),
  setFrameMode: vi.fn(),
  closeFrame: vi.fn(() => {
    shellStateMock.frameMode.value = 'closed';
  }),
  toggleFrameMode: vi.fn((nextMode: 'nav' | 'brightness' | 'status') => {
    shellStateMock.frameMode.value = shellStateMock.frameMode.value === nextMode ? 'closed' : nextMode;
  }),
  notify: vi.fn(),
  dismissNotification: vi.fn(),
};

vi.mock('@shell/composables/useShellState', () => ({
  useShellState: () => shellStateMock,
}));

afterEach(() => {
  document.head.innerHTML = '';
  vi.clearAllMocks();
  shellStateMock.breakpoint.value = 'desktop';
  shellStateMock.isPhone.value = false;
  shellStateMock.isTablet.value = false;
  shellStateMock.isDesktop.value = true;
  shellStateMock.frameMode.value = 'closed';
});

describe('App shell', () => {
  it('renders the page component inside the desktop shell', async () => {
    const App = (await import('./App.vue')).default;
    const page = markRaw(defineComponent({
      template: '<section class="page-stub">Page body</section>',
    }));
    const router = createRouter({
      history: createMemoryHistory(),
      routes: [
        {
          path: '/',
          component: page,
          meta: {
            pageId: 'home',
            navRoot: 'root.home',
            navLabel: 'Home',
          },
        },
        {
          path: '/settings',
          component: page,
          meta: {
            pageId: 'settings',
            navRoot: 'root.settings',
            navLabel: 'Settings',
          },
        },
        {
          path: '/tools/',
          component: page,
          meta: {
            pageId: 'tools',
            navRoot: 'root.tools',
            navLabel: 'Tools',
          },
        },
      ],
    });
    await router.push('/');
    await router.isReady();

    const wrapper = mount(App, {
      global: {
        plugins: [router],
      },
    });

    expect(wrapper.find('.page-stub').exists()).toBe(true);
    expect(wrapper.text()).toContain('Page body');
    expect(wrapper.find('.nav-rail').exists()).toBe(false);
    expect(wrapper.find('.control-strip').exists()).toBe(true);
    expect(wrapper.attributes('data-breakpoint')).toBe('desktop');

    await wrapper.get('.menu-button').trigger('click');

    expect(shellStateMock.toggleFrameMode).toHaveBeenCalledWith('nav');
    expect(wrapper.find('.header-menu-panel').exists()).toBe(true);
    expect(wrapper.text()).toContain('Settings');
  });

  it('renders the mobile dock and compact summary on phone layouts', async () => {
    shellStateMock.breakpoint.value = 'phone';
    shellStateMock.isPhone.value = true;
    shellStateMock.isDesktop.value = false;

    const App = (await import('./App.vue')).default;
    const page = markRaw(defineComponent({
      template: '<section class="page-stub">Phone body</section>',
    }));
    const router = createRouter({
      history: createMemoryHistory(),
      routes: [
        {
          path: '/',
          component: page,
          meta: {
            pageId: 'home',
            navRoot: 'root.home',
            navLabel: 'Home',
          },
        },
        {
          path: '/settings',
          component: page,
          meta: {
            pageId: 'settings',
            navRoot: 'root.settings',
            navLabel: 'Settings',
          },
        },
        {
          path: '/tools/',
          component: page,
          meta: {
            pageId: 'tools',
            navRoot: 'root.tools',
            navLabel: 'Tools',
          },
        },
      ],
    });
    await router.push('/');
    await router.isReady();

    const wrapper = mount(App, {
      global: {
        plugins: [router],
      },
    });

    expect(wrapper.find('.header-summary').text()).toContain('Ready · Power on');
    expect(wrapper.find('.mobile-dock').exists()).toBe(true);
    expect(wrapper.find('.control-strip').exists()).toBe(false);
  });
});