import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vite';

import {
  createBuildInputMap,
  createGeneratedPageOutputPlugin,
  createModulePageDevServerPlugin,
  loadPageInputs,
} from './build/pageInputs';
import { createShellHtmlPlugin } from './build/shellHtml';

const webRoot = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(webRoot, '..');

function loadModuleAliases()
{
  const generatedAliasesPath = path.resolve(webRoot, 'build-generated/module-aliases.generated.json');
  const aliases = [
    {
      find: '@shell',
      replacement: path.resolve(webRoot, 'src')
    },
    {
      find: '@msgpack/msgpack',
      replacement: path.resolve(webRoot, 'node_modules/@msgpack/msgpack/dist.esm/index.mjs')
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

const pageInputs = loadPageInputs({ webRoot, repoRoot });

export default defineConfig({
  plugins: [
    createModulePageDevServerPlugin({
      pageInputs,
    }),
    createGeneratedPageOutputPlugin({
      pageInputs,
      outputRoot: path.resolve(webRoot, '../data/www'),
    }),
    createShellHtmlPlugin({
      webRoot,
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
