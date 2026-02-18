import { defineConfig } from 'vite';

export default defineConfig({
  build: {
    outDir: '../data/www',
    emptyOutDir: true,
    rollupOptions: {
      output: {
        manualChunks: undefined
      }
    }
  },
  server: {
    proxy: {
      '/api': 'http://picoled.local'
    }
  }
});
