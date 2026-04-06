import { createApp } from 'vue';

import App from '@shell/App.vue';
import { router } from '@src/router';
import '@src/styles/tokens.css';
import '@src/styles/base.css';
import '@src/styles/layout.css';

const app = createApp(App);
app.use(router);

void router.isReady().finally(() => {
    app.mount('#app');
});