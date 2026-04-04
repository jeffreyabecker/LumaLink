import type { ShellNotification } from '../state';

export interface ShellNotificationsHost extends HTMLElement
{
    setNotifications(notifications: ShellNotification[]): void;
}

const notificationTemplate = (() => {
    const template = document.createElement('template');
    template.innerHTML = '<li class="picoled-shell__notification-item"><span class="picoled-shell__notification-text"></span></li>';
    return template;
})();

function ensureList(host: HTMLElement): HTMLUListElement | null
{
    const existingList = host.querySelector('[data-shell-notifications-list]');
    if (existingList instanceof HTMLUListElement)
    {
        return existingList;
    }

    const list = document.createElement('ul');
    list.className = 'picoled-shell__notifications-list';
    list.hidden = true;
    list.setAttribute('data-shell-notifications-list', '');
    host.append(list);
    return list;
}

export function connectNotificationsHost(host: HTMLElement | null): ShellNotificationsHost | null
{
    if (!(host instanceof HTMLElement))
    {
        return null;
    }

    const list = ensureList(host);

    const notificationsHost = host as ShellNotificationsHost;
    notificationsHost.setNotifications = (notifications) => {
        if (!(list instanceof HTMLUListElement))
        {
            return;
        }

        list.replaceChildren();

        for (const notification of notifications)
        {
            const item = notificationTemplate.content.firstElementChild?.cloneNode(true);
            if (!(item instanceof HTMLLIElement))
            {
                continue;
            }

            item.setAttribute('data-level', notification.level);
            const text = item.querySelector('.picoled-shell__notification-text');
            if (text instanceof HTMLElement)
            {
                text.textContent = notification.message;
            }

            list.append(item);
        }

        const hasNotifications = notifications.length > 0;
        host.hidden = !hasNotifications;
        list.hidden = !hasNotifications;
    };

    return notificationsHost;
}

export class PicoLedShellNotificationsElement extends HTMLElement
{
    setNotifications(notifications: ShellNotification[]): void
    {
        connectNotificationsHost(this)?.setNotifications(notifications);
    }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-shell-notifications'))
{
    customElements.define('picoled-shell-notifications', PicoLedShellNotificationsElement);
}