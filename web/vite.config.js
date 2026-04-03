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
  const generatedAliasesPath = path.resolve(__dirname, 'build-generated/module-aliases.generated.json');
  const aliases = [
    {
      find: '@shell',
      replacement: path.resolve(__dirname, 'src')
    },
    {
      find: '@msgpack/msgpack',
      replacement: path.resolve(__dirname, 'node_modules/@msgpack/msgpack/dist.esm/index.mjs')
    }
  ];
  if (!fs.existsSync(generatedAliasesPath))
  {
    return aliases;
  }

  const document = JSON.parse(fs.readFileSync(generatedAliasesPath, 'utf8'));
  const moduleAliases = document?.aliases ?? {};
  return aliases.concat(Object.entries(moduleAliases).map(([name, relativePath]) => ({
    find: `@modules/${name}`,
    replacement: path.resolve(repoRoot, relativePath)
  })));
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
