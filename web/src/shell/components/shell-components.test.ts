import { RouterLinkStub, mount } from '@vue/test-utils';
import { nextTick } from 'vue';
import { afterEach, describe, expect, it, vi } from 'vitest';

import AppHeader from './AppHeader.vue';
import ControlStrip from './ControlStrip.vue';
import MobileDock from './MobileDock.vue';
import NavRail from './NavRail.vue';
import NotificationToast from './NotificationToast.vue';
import StatusPill from './StatusPill.vue';

afterEach(() => {
  vi.restoreAllMocks();
  document.body.innerHTML = '';
});

describe('StatusPill', () => {
  it('renders the label and tone data attribute', () => {
    const wrapper = mount(StatusPill, {
      props: {
        label: 'Connected',
        tone: 'success',
      },
    });

    expect(wrapper.text()).toContain('Connected');
    expect(wrapper.attributes('data-tone')).toBe('success');
  });
});

describe('NotificationToast', () => {
  it('emits dismiss with the notification id', async () => {
    const wrapper = mount(NotificationToast, {
      props: {
        notification: {
          id: 9,
          tone: 'warning',
          message: 'Warning message',
        },
      },
    });

    await wrapper.get('button').trigger('click');

    expect(wrapper.emitted('dismiss')).toEqual([[9]]);
  });
});

describe('AppHeader', () => {
  it('renders the title and emits toggleMenu', async () => {
    const wrapper = mount(AppHeader, {
      props: {
        title: 'Home',
        summary: 'Ready',
        showSummary: true,
        menuExpanded: false,
      },
      slots: {
        default: '<div class="header-slot-stub">Slot body</div>',
      },
    });

    expect(wrapper.text()).toContain('Home');
    expect(wrapper.text()).toContain('Ready');
    expect(wrapper.find('.header-slot-stub').exists()).toBe(true);
    expect(wrapper.find('.menu-button-icon svg').exists()).toBe(true);
    expect(wrapper.text()).not.toContain('Settings');

    await wrapper.get('button').trigger('click');

    expect(wrapper.emitted('toggleMenu')).toHaveLength(1);
  });
});

describe('ControlStrip', () => {
  it('filters healthy statuses, shows exceptional notifications, and emits actions', async () => {
    const wrapper = mount(ControlStrip, {
      props: {
        connectionLabel: 'Connected',
        connectionTone: 'success',
        runtimeLabel: 'Runtime ready',
        runtimeTone: 'success',
        authorityLabel: 'Local control',
        authorityTone: 'success',
        power: 'on',
        powerControlEnabled: true,
        brightness: 128,
        brightnessMin: 0,
        brightnessMax: 255,
        brightnessEnabled: true,
        loading: false,
        notifications: [
          {
            id: 2,
            tone: 'danger',
            message: 'Alert',
          },
          {
            id: 3,
            tone: 'success',
            message: 'Saved',
          },
        ],
      },
    });

    expect(wrapper.text()).not.toContain('Connected');
    expect(wrapper.text()).not.toContain('Runtime ready');
    expect(wrapper.text()).not.toContain('Local control');
    expect(wrapper.text()).toContain('Alert');
    expect(wrapper.text()).not.toContain('Saved');
    expect(wrapper.find('.power-toggle .control-icon').text()).toBe('⏻');
    expect(wrapper.find('.brightness-label .control-icon').text()).toBe('☼');

    await wrapper.get('.power-toggle').trigger('click');
    await wrapper.get('.brightness-slider').setValue(200);
    await wrapper.get('.notification-dismiss').trigger('click');

    expect(wrapper.emitted('togglePower')).toHaveLength(1);
    expect(wrapper.emitted('commitBrightness')).toEqual([[200]]);
    expect(wrapper.emitted('dismissNotification')).toEqual([[2]]);
  });
});

describe('NavRail', () => {
  it('renders current navigation entries with hrefs and aria-current', () => {
    const wrapper = mount(NavRail, {
      props: {
        rootLabel: 'Home',
        currentPage: 'home',
        entries: [
          {
            id: 'home',
            label: 'Home',
            parentId: 'root.home',
            order: 10,
            sourceModule: 'web_frontend',
            sourcePath: 'modules/web_frontend/web/index.html',
          },
        ],
      },
      global: {
        stubs: {
          RouterLink: RouterLinkStub,
        },
      },
    });

    const link = wrapper.getComponent(RouterLinkStub);
    expect(link.props('to')).toBe('/');
    expect(link.attributes('aria-current')).toBe('page');
    expect(wrapper.text()).toContain('Home');
  });
});

describe('MobileDock', () => {
  it('renders the status panel and emits dismiss and close actions', async () => {
    const wrapper = mount(MobileDock, {
      props: {
        frameMode: 'status',
        power: 'on',
        powerControlEnabled: true,
        brightness: 120,
        brightnessMin: 0,
        brightnessMax: 255,
        brightnessEnabled: true,
        loading: false,
        statusLevel: 'warning',
        statusSummary: 'Runtime degraded',
        connectionLabel: 'Connected',
        connectionTone: 'success',
        runtimeLabel: 'Runtime degraded',
        runtimeTone: 'warning',
        authorityLabel: 'Global controls unavailable',
        authorityTone: 'warning',
        roots: [
          {
            id: 'root.home',
            destinationId: 'home',
            label: 'Home',
            order: 10,
            shellArea: 'primary',
            phoneNav: 'bottom',
          },
          {
            id: 'root.settings',
            destinationId: 'settings',
            label: 'Settings',
            order: 20,
            shellArea: 'settings',
            phoneNav: 'more',
          },
        ],
        rootLabel: 'Home',
        currentRootId: 'root.home',
        entries: [
          {
            id: 'home',
            label: 'Home',
            parentId: 'root.home',
            order: 10,
            sourceModule: 'web_frontend',
            sourcePath: 'modules/web_frontend/web/index.html',
          },
        ],
        currentPage: 'home',
        notifications: [
          {
            id: 7,
            tone: 'warning',
            message: 'Watch this',
          },
        ],
      },
      attachTo: document.body,
      global: {
        stubs: {
          RouterLink: RouterLinkStub,
        },
      },
    });

    expect(wrapper.text()).toContain('Runtime degraded');
    expect(wrapper.text()).toContain('Global controls unavailable');

    await wrapper.get('.notification-dismiss').trigger('click');
    await wrapper.get('.dock-panel-close').trigger('click');

    expect(wrapper.emitted('dismissNotification')).toEqual([[7]]);
    expect(wrapper.emitted('closePanel')).toHaveLength(1);
  });

  it('renders root links including Settings in the nav panel', () => {
    const wrapper = mount(MobileDock, {
      props: {
        frameMode: 'nav',
        power: 'on',
        powerControlEnabled: true,
        brightness: 120,
        brightnessMin: 0,
        brightnessMax: 255,
        brightnessEnabled: true,
        loading: false,
        statusLevel: 'warning',
        statusSummary: 'Runtime degraded',
        connectionLabel: 'Connected',
        connectionTone: 'success',
        runtimeLabel: 'Runtime degraded',
        runtimeTone: 'warning',
        authorityLabel: 'Global controls unavailable',
        authorityTone: 'warning',
        roots: [
          {
            id: 'root.home',
            destinationId: 'home',
            label: 'Home',
            order: 10,
            shellArea: 'primary',
            phoneNav: 'bottom',
          },
          {
            id: 'root.settings',
            destinationId: 'settings',
            label: 'Settings',
            order: 20,
            shellArea: 'settings',
            phoneNav: 'more',
          },
        ],
        rootLabel: 'Home',
        currentRootId: 'root.home',
        entries: [],
        currentPage: 'home',
        notifications: [],
      },
      global: {
        stubs: {
          RouterLink: RouterLinkStub,
        },
      },
    });

    expect(wrapper.text()).toContain('Settings');
    const rootLinks = wrapper.findAllComponents(RouterLinkStub);
    expect(rootLinks.some((link) => link.props('to') === '/settings/')).toBe(true);
  });

  it('emits panel toggles, power, brightness, and escape-close actions', async () => {
    const wrapper = mount(MobileDock, {
      props: {
        frameMode: 'brightness',
        power: 'on',
        powerControlEnabled: true,
        brightness: 64,
        brightnessMin: 0,
        brightnessMax: 255,
        brightnessEnabled: true,
        loading: false,
        statusLevel: 'healthy',
        statusSummary: 'Ready',
        connectionLabel: 'Connected',
        connectionTone: 'success',
        runtimeLabel: 'Runtime ready',
        runtimeTone: 'success',
        authorityLabel: 'Local control',
        authorityTone: 'success',
        roots: [
          {
            id: 'root.home',
            destinationId: 'home',
            label: 'Home',
            order: 10,
            shellArea: 'primary',
            phoneNav: 'bottom',
          },
          {
            id: 'root.settings',
            destinationId: 'settings',
            label: 'Settings',
            order: 20,
            shellArea: 'settings',
            phoneNav: 'more',
          },
        ],
        rootLabel: 'Home',
        currentRootId: 'root.home',
        entries: [],
        currentPage: 'home',
        notifications: [],
      },
      attachTo: document.body,
    });

    const dockButtons = wrapper.findAll('.dock-button');
    await dockButtons[0].trigger('click');
    await dockButtons[1].trigger('click');
    await dockButtons[2].trigger('click');
    await dockButtons[3].trigger('click');
    await wrapper.get('.dock-slider').setValue(90);

    window.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' }));
    await nextTick();

    expect(wrapper.emitted('togglePower')).toHaveLength(1);
    expect(wrapper.emitted('togglePanel')).toEqual([['brightness'], ['status'], ['nav']]);
    expect(wrapper.emitted('commitBrightness')).toEqual([[90]]);
    expect(wrapper.emitted('closePanel')).toHaveLength(1);
    expect(dockButtons[0].attributes('title')).toContain('Power');
    expect(dockButtons[1].attributes('title')).toContain('Brightness');
  });
});