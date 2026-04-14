import { mount } from '@vue/test-utils';
import { describe, expect, it } from 'vitest';

import ActionGroup from './ActionGroup.vue';
import DraftBadge from './DraftBadge.vue';
import EmptyState from './EmptyState.vue';
import PrimaryDetailLayout from './PrimaryDetailLayout.vue';

describe('PrimaryDetailLayout', () => {
    it('renders primary and detail slots and emits back on request', async () => {
        const wrapper = mount(PrimaryDetailLayout, {
            props: {
                activePanel: 'detail',
                detailLabel: 'Editor',
                showBackButton: true,
            },
            slots: {
                primary: '<div class="primary-slot">Primary</div>',
                detail: '<div class="detail-slot">Detail</div>',
            },
        });

        expect(wrapper.find('.primary-slot').exists()).toBe(true);
        expect(wrapper.find('.detail-slot').exists()).toBe(true);
        expect(wrapper.text()).toContain('Editor');

        await wrapper.get('.primary-detail-back').trigger('click');

        expect(wrapper.emitted('back')).toHaveLength(1);
    });
});

describe('EmptyState', () => {
    it('renders the loading state', () => {
        const wrapper = mount(EmptyState, {
            props: {
                status: 'loading',
                message: 'Loading outputs',
            },
        });

        expect(wrapper.find('.empty-state-spinner').exists()).toBe(true);
        expect(wrapper.text()).toContain('Loading outputs');
    });

    it('renders error content and retry slot', () => {
        const wrapper = mount(EmptyState, {
            props: {
                status: 'error',
                message: 'Unable to load outputs',
                error: 'HTTP 500',
            },
            slots: {
                retry: '<button class="retry-stub">Retry</button>',
            },
        });

        expect(wrapper.text()).toContain('Unable to load outputs');
        expect(wrapper.text()).toContain('HTTP 500');
        expect(wrapper.find('.retry-stub').exists()).toBe(true);
    });
});

describe('ActionGroup', () => {
    it('renders slotted actions', () => {
        const wrapper = mount(ActionGroup, {
            slots: {
                default: '<button>Save</button><button>Reset</button>',
            },
        });

        expect(wrapper.text()).toContain('Save');
        expect(wrapper.text()).toContain('Reset');
    });
});

describe('DraftBadge', () => {
    it('renders new draft state', () => {
        const wrapper = mount(DraftBadge, {
            props: {
                mode: 'create',
            },
        });

        expect(wrapper.text()).toContain('New draft');
        expect(wrapper.attributes('data-tone')).toBe('warning');
    });

    it('renders saved state', () => {
        const wrapper = mount(DraftBadge, {
            props: {
                mode: null,
            },
        });

        expect(wrapper.text()).toContain('Saved');
        expect(wrapper.attributes('data-tone')).toBe('success');
    });
});