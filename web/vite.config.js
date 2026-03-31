import fs from 'node:fs';
import path from 'node:path';
import { defineConfig } from 'vite';

import {
  createBuildInputMap,
  createGeneratedPageOutputPlugin,
  createModulePageDevServerPlugin,
  loadPageInputs,
} from './build/pageInputs.js';
import { createShellHtmlPlugin } from './build/shellHtml.js';

function loadModuleAliases()
{
  const repoRoot = path.resolve(__dirname, '..');
  const generatedAliasesPath = path.resolve(__dirname, 'generated/module-aliases.generated.json');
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
const pageInputs = loadPageInputs({ webRoot: __dirname, repoRoot });

export default defineConfig({
  plugins: [
    createModulePageDevServerPlugin({
      pageInputs,
    }),
    createGeneratedPageOutputPlugin({
      pageInputs,
      outputRoot: path.resolve(__dirname, '../data/www'),
    }),
    createShellHtmlPlugin({
      webRoot: __dirname,
      repoRoot,
      pageInputs,
    })
  ],
  resolve: {
    alias: loadModuleAliases()
  },
  build: {
    outDir: '../data/www',
    emptyOutDir: true,
    rollupOptions: {
      input: createBuildInputMap(pageInputs),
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
