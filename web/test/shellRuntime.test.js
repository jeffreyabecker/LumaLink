import test from 'node:test';
import assert from 'node:assert/strict';

import {
  bindNavigationEnhancement,
  bindShellFrameEnhancement,
  enhanceShell,
  resolveShellArea,
  resolveShellBreakpoint,
} from '../src/shellRuntime.js';


function createDocumentStub()
{
  const currentLink = {
    navId: 'home.overview',
    focused: false,
    classList: {
      state: new Set(),
      toggle(name, enabled)
      {
        if (enabled)
        {
          this.state.add(name);
        }
        else
        {
          this.state.delete(name);
        }
      }
    },
    getAttribute(name)
    {
      if (name === 'data-nav-id')
      {
        return this.navId;
      }

      return this[name] ?? null;
    },
    setAttribute(name, value)
    {
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this[name];
    },
    focus()
    {
      this.focused = true;
    }
  };

  const otherLink = {
    navId: 'tools.composite',
    classList: {
      state: new Set(['is-current']),
      toggle(name, enabled)
      {
        if (enabled)
        {
          this.state.add(name);
        }
        else
        {
          this.state.delete(name);
        }
      }
    },
    getAttribute(name)
    {
      if (name === 'data-nav-id')
      {
        return this.navId;
      }

      return this[name] ?? null;
    },
    setAttribute(name, value)
    {
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this[name];
    }
  };

  const navigationRoot = {
    attrs: {},
    listeners: {},
    querySelectorAll()
    {
      return [currentLink, otherLink];
    },
    getAttribute(name)
    {
      return this.attrs[name] ?? null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    },
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    }
  };

  const navigationToggle = {
    attrs: {
      'aria-expanded': 'false'
    },
    listeners: {},
    getAttribute(name)
    {
      return this.attrs[name] ?? null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    },
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    }
  };

  const navigationDismiss = {
    listeners: {},
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    }
  };

  const shellRoot = {
    attrs: {
      'data-shell-template': 'app-shell',
      'data-nav-root': 'root.home',
      'data-current-page': 'home.overview',
    },
    getAttribute(name)
    {
      return this.attrs[name] ?? null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
    },
    querySelector(selector)
    {
      if (selector === '[data-shell-navigation]')
      {
        return navigationRoot;
      }
      if (selector === '[data-shell-nav-frame]')
      {
        return { nodeName: 'DIV' };
      }
      if (selector === '[data-shell-nav-toggle]')
      {
        return navigationToggle;
      }
      if (selector === '[data-shell-nav-dismiss]')
      {
        return navigationDismiss;
      }

      return null;
    }
  };

  const pageRoot = {
    attrs: {},
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  };

  const documentElement = {
    attrs: {},
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    }
  };

  return {
    currentLink,
    otherLink,
    navigationRoot,
    navigationToggle,
    navigationDismiss,
    document: {
      listeners: {},
      defaultView: {
        innerWidth: 1280,
        listeners: {},
        addEventListener(name, handler)
        {
          this.listeners[name] = handler;
        }
      },
      documentElement,
      addEventListener(name, handler)
      {
        this.listeners[name] = handler;
      },
      querySelector(selector)
      {
        if (selector === '[data-shell-template][data-nav-root][data-current-page]')
        {
          return shellRoot;
        }
        if (selector === '[data-shell-slot="page"]')
        {
          return pageRoot;
        }
        return null;
      }
    }
  };
}


test('enhanceShell reads baked shell context and refines nav state', () => {
  const { document, currentLink, otherLink, navigationRoot, navigationToggle } = createDocumentStub();
  const context = enhanceShell(document);

  assert.equal(context?.currentPage, 'home.overview');
  assert.equal(context?.shellTemplate, 'app-shell');
  assert.equal(currentLink['aria-current'], 'page');
  assert.equal(otherLink['aria-current'], undefined);
  assert.equal(otherLink.classList.state.has('is-current'), false);
  assert.equal(document.documentElement.attrs['data-current-page'], 'home.overview');
  assert.equal(navigationRoot.attrs['data-shell-navigation-bound'], 'true');
  assert.equal(context.shellRoot.attrs['data-shell-breakpoint'], 'desktop');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'false');
});


test('bindNavigationEnhancement marks pending navigation for other pages', () => {
  const { document, navigationRoot, otherLink } = createDocumentStub();
  const context = enhanceShell(document);
  bindNavigationEnhancement(context);

  let prevented = false;
  navigationRoot.listeners.click({
    target: {
      closest()
      {
        return otherLink;
      }
    },
    preventDefault()
    {
      prevented = true;
    }
  });

  assert.equal(prevented, false);
  assert.equal(context.shellRoot.attrs['data-shell-nav-pending'], 'tools.composite');
  assert.equal(context.pageRoot['aria-busy'], 'true');
  assert.equal(otherLink.classList.state.has('is-pending'), true);
});


test('bindNavigationEnhancement prevents redundant same-page navigation', () => {
  const { document, navigationRoot, currentLink } = createDocumentStub();
  const context = enhanceShell(document);

  let prevented = false;
  navigationRoot.listeners.click({
    target: {
      closest()
      {
        return currentLink;
      }
    },
    preventDefault()
    {
      prevented = true;
    }
  });

  assert.equal(prevented, true);
  assert.equal(currentLink.focused, true);
  assert.equal(context.shellRoot.attrs['data-shell-nav-pending'], undefined);
});


test('resolveShellBreakpoint returns desktop tablet and phone bands', () => {
  assert.equal(resolveShellBreakpoint({ innerWidth: 1440 }), 'desktop');
  assert.equal(resolveShellBreakpoint({ innerWidth: 960 }), 'tablet');
  assert.equal(resolveShellBreakpoint({ innerWidth: 640 }), 'phone');
});


test('resolveShellArea returns primary and settings areas', () => {
  assert.equal(resolveShellArea('root.home'), 'primary');
  assert.equal(resolveShellArea('root.settings'), 'settings');
  assert.equal(resolveShellArea('root.unknown'), 'unknown');
});


test('bindShellFrameEnhancement toggles navigation on constrained layouts', () => {
  const { document, navigationToggle, navigationDismiss } = createDocumentStub();
  document.defaultView.innerWidth = 900;

  const context = enhanceShell(document);
  bindShellFrameEnhancement(context);

  navigationToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-nav-open'], 'true');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'true');

  navigationDismiss.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-nav-open'], 'false');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'false');
});


test('bindShellFrameEnhancement closes constrained navigation on escape and resize', () => {
  const { document, navigationToggle } = createDocumentStub();
  document.defaultView.innerWidth = 640;

  const context = enhanceShell(document);
  navigationToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-nav-open'], 'true');

  document.listeners.keydown({ key: 'Escape' });
  assert.equal(context.shellRoot.attrs['data-shell-nav-open'], 'false');

  document.defaultView.innerWidth = 1320;
  document.defaultView.listeners.resize();
  assert.equal(context.shellRoot.attrs['data-shell-breakpoint'], 'desktop');
  assert.equal(context.shellRoot.attrs['data-shell-nav-open'], 'false');
});


test('enhanceShell stamps shell area for settings pages', () => {
  const { document } = createDocumentStub();
  document.querySelector = (selector) => {
    if (selector === '[data-shell-template][data-nav-root][data-current-page]')
    {
      return {
        attrs: {
          'data-shell-template': 'app-shell',
          'data-nav-root': 'root.settings',
          'data-current-page': 'settings.overview',
        },
        getAttribute(name)
        {
          return this.attrs[name] ?? null;
        },
        setAttribute(name, value)
        {
          this.attrs[name] = value;
        },
        removeAttribute(name)
        {
          delete this.attrs[name];
        },
        querySelector(selectorValue)
        {
          if (selectorValue === '[data-shell-navigation]')
          {
            return {
              attrs: {},
              listeners: {},
              querySelectorAll()
              {
                return [];
              },
              getAttribute(name)
              {
                return this.attrs[name] ?? null;
              },
              setAttribute(name, value)
              {
                this.attrs[name] = value;
              },
              addEventListener(name, handler)
              {
                this.listeners[name] = handler;
              }
            };
          }
          if (selectorValue === '[data-shell-nav-toggle]')
          {
            return {
              attrs: {},
              listeners: {},
              setAttribute(name, value)
              {
                this.attrs[name] = value;
              },
              addEventListener(name, handler)
              {
                this.listeners[name] = handler;
              }
            };
          }
          if (selectorValue === '[data-shell-nav-dismiss]')
          {
            return {
              listeners: {},
              addEventListener(name, handler)
              {
                this.listeners[name] = handler;
              }
            };
          }
          if (selectorValue === '[data-shell-nav-frame]')
          {
            return { nodeName: 'DIV' };
          }

          return null;
        }
      };
    }

    if (selector === '[data-shell-slot="page"]')
    {
      return {
        attrs: {},
        setAttribute(name, value)
        {
          this.attrs[name] = value;
        },
        removeAttribute(name)
        {
          delete this.attrs[name];
        }
      };
    }

    return null;
  };

  const context = enhanceShell(document);
  assert.equal(context?.shellRoot.attrs['data-shell-area'], 'settings');
  assert.equal(document.documentElement.attrs['data-shell-area'], 'settings');
});