import { mount } from '@vue/test-utils';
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
    });

    expect(wrapper.text()).toContain('Home');
    expect(wrapper.text()).toContain('Ready');

    await wrapper.get('button').trigger('click');

    expect(wrapper.emitted('toggleMenu')).toHaveLength(1);
  });
});

describe('ControlStrip', () => {
  it('renders pills and emits power, brightness, and notification actions', async () => {
    const wrapper = mount(ControlStrip, {
      props: {
        connectionLabel: 'Connected',
        connectionTone: 'success',
        runtimeLabel: 'Runtime ready',
        runtimeTone: 'success',
        authorityLabel: 'Local control',
        authorityTone: 'success',
        power: 'on',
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
        ],
      },
    });

    expect(wrapper.text()).toContain('Connected');
    expect(wrapper.text()).toContain('Runtime ready');
    expect(wrapper.text()).toContain('Local control');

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
    });

    const link = wrapper.get('a');
    expect(link.attributes('href')).toBe('/');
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
        rootLabel: 'Home',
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
    });

    expect(wrapper.text()).toContain('Runtime degraded');
    expect(wrapper.text()).toContain('Global controls unavailable');

    await wrapper.get('.notification-dismiss').trigger('click');
    await wrapper.get('.dock-panel-close').trigger('click');

    expect(wrapper.emitted('dismissNotification')).toEqual([[7]]);
    expect(wrapper.emitted('closePanel')).toHaveLength(1);
  });

  it('emits panel toggles, power, brightness, and escape-close actions', async () => {
    const wrapper = mount(MobileDock, {
      props: {
        frameMode: 'brightness',
        power: 'on',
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
        rootLabel: 'Home',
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
  });
});