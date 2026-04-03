const ShellNotificationsElementBase = globalThis.HTMLElement ?? class {};

function setHidden(element, hidden)
{
  if (!element)
  {
    return;
  }

  if (hidden)
  {
    element.setAttribute?.('hidden', 'hidden');
    return;
  }

  element.removeAttribute?.('hidden');
}

function clearList(node)
{
  if (!node?.removeChild || !node.firstChild)
  {
    return;
  }

  while (node.firstChild)
  {
    node.removeChild(node.firstChild);
  }
}

function renderNotifications(host, notifications, documentRef)
{
  const items = Array.isArray(notifications) ? notifications : [];
  const list = host?.querySelector?.('[data-shell-notifications-list]') ?? null;

  setHidden(host, items.length === 0);
  setHidden(list, items.length === 0);

  if (!list)
  {
    return;
  }

  clearList(list);
  if (!documentRef?.createElement)
  {
    list.items = items;
    return;
  }

  for (const notification of items)
  {
    const item = documentRef.createElement('li');
    item.className = 'picoled-shell__notification-item';
    item.setAttribute('data-level', notification.level);

    const text = documentRef.createElement('p');
    text.className = 'picoled-shell__notification-text';
    text.textContent = notification.message;
    item.appendChild(text);
    list.appendChild(item);
  }
}

export function connectShellNotificationsHost(host, documentRef = globalThis.document)
{
  if (!host)
  {
    return null;
  }

  if (typeof host.setNotifications !== 'function')
  {
    host.setNotifications = (notifications) => {
      renderNotifications(host, notifications, documentRef);
    };
  }

  return host;
}

class PicoLedShellNotificationsElement extends ShellNotificationsElementBase
{
  connectedCallback()
  {
    connectShellNotificationsHost(this, this.ownerDocument ?? globalThis.document);
  }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-shell-notifications'))
{
  customElements.define('picoled-shell-notifications', PicoLedShellNotificationsElement);
}