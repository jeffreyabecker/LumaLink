import { readonly, ref } from 'vue';

export type ShellNotificationTone = 'success' | 'warning' | 'danger' | 'loading';

export interface ShellNotification
{
    id: number;
    tone: ShellNotificationTone;
    message: string;
}

export interface NotifyInput
{
    tone: ShellNotificationTone;
    message: string;
}

const MaxNotifications = 4;

const notifications = ref<Array<ShellNotification>>([]);
let nextNotificationId = 1;

export function useNotifications()
{
    function notify(input: NotifyInput)
    {
        const notification: ShellNotification = {
            id: nextNotificationId,
            tone: input.tone,
            message: input.message,
        };
        nextNotificationId += 1;

        notifications.value = [notification, ...notifications.value].slice(0, MaxNotifications);
        return notification;
    }

    function dismiss(notificationId: number)
    {
        notifications.value = notifications.value.filter((notification) => notification.id !== notificationId);
    }

    return {
        notifications: readonly(notifications),
        notify,
        dismiss,
    };
}