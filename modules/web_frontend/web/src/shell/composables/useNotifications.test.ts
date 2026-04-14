import { describe, expect, it, vi } from 'vitest';

describe('useNotifications', () => {
    it('keeps the newest four notifications and evicts the oldest', async () => {
        vi.resetModules();
        const { useNotifications } = await import('./useNotifications');
        const notifications = useNotifications();

        notifications.notify({ tone: 'success', message: 'one' });
        notifications.notify({ tone: 'success', message: 'two' });
        notifications.notify({ tone: 'warning', message: 'three' });
        notifications.notify({ tone: 'danger', message: 'four' });
        notifications.notify({ tone: 'loading', message: 'five' });

        expect(notifications.notifications.value).toHaveLength(4);
        expect(notifications.notifications.value.map((entry) => entry.message)).toEqual(['five', 'four', 'three', 'two']);
    });

    it('dismisses notifications by id', async () => {
        vi.resetModules();
        const { useNotifications } = await import('./useNotifications');
        const notifications = useNotifications();
        const created = notifications.notify({ tone: 'success', message: 'dismiss me' });

        notifications.dismiss(created.id);

        expect(notifications.notifications.value).toEqual([]);
    });
});