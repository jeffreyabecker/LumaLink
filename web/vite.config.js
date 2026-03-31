import fs from 'node:fs';
import path from 'node:path';
import { defineConfig } from 'vite';

import { createShellHtmlPlugin } from './build/shellHtml.js';

function loadModuleAliases()
{
  const repoRoot = path.resolve(__dirname, '..');
  const generatedAliasesPath = path.resolve(__dirname, 'src/modules/module-aliases.generated.json');
  if (!fs.existsSync(generatedAliasesPath))
  {
    return [];
  }

  const document = JSON.parse(fs.readFileSync(generatedAliasesPath, 'utf8'));
  const aliases = document?.aliases ?? {};
  return Object.entries(aliases).map(([name, relativePath]) => ({
    find: `@modules/${name}`,
    replacement: path.resolve(repoRoot, relativePath)
  }));
}

const repoRoot = path.resolve(__dirname, '..');

export default defineConfig({
  plugins: [
    createShellHtmlPlugin({
      webRoot: __dirname,
      repoRoot,
    })
  ],
  resolve: {
    alias: loadModuleAliases()
  },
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
