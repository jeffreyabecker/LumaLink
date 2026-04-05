import { createApp } from 'vue';

import App from '@shell/App.vue';
import HomePage from '@src/pages/HomePage.vue';
import '@src/styles/tokens.css';
import '@src/styles/base.css';
import '@src/styles/layout.css';

createApp(App, { page: HomePage }).mount('#app');