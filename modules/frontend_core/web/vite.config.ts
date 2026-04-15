import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import vue from '@vitejs/plugin-vue';
import { defineConfig } from 'vitest/config';

const webRoot = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(webRoot, '../../..');
const configuredOutDir = process.env.LUMALINK_WEB_OUT_DIR;
const buildOutDir = configuredOutDir
  ? path.isAbsolute(configuredOutDir)
    ? configuredOutDir
    : path.resolve(repoRoot, configuredOutDir)
  : path.resolve(repoRoot, 'data/www');

function loadModuleAliases()
{
  const generatedAliasesPath = path.resolve(webRoot, 'build-generated/module-aliases.generated.json');
  const aliases = [
    {
      find: '@src',
      replacement: path.resolve(webRoot, 'src')
    },
    {
      find: '@shell',
      replacement: path.resolve(webRoot, 'src/shell')
    }
  ];
  if (!fs.existsSync(generatedAliasesPath))
  {
    return aliases;
  }

  const document = JSON.parse(fs.readFileSync(generatedAliasesPath, 'utf8'));
  const moduleAliases = document?.aliases ?? {};
  for (const [name, relativePath] of Object.entries(moduleAliases))
  {
    if (typeof relativePath !== 'string')
    {
      continue;
    }

    aliases.push({
      find: `@modules/${name}`,
      replacement: path.resolve(repoRoot, relativePath)
    });
  }

  return aliases;
}

export default defineConfig({
  plugins: [
    vue(),
  ],
  resolve: {
    alias: loadModuleAliases(),
    dedupe: ['vue', 'vue-router', '@vue/test-utils'],
  },
  build: {
    outDir: buildOutDir,
    emptyOutDir: true,
    target: 'es2022',
  },
  server: {
    fs: {
      allow: [repoRoot]
    },
    proxy: (() => {
      const apiBase = process.env.LUMALINK_API_BASE || 'http://lumalink.local';
      const wsBase = apiBase.replace(/^http/, 'ws');
      return {
        '/api': {
          target: apiBase,
          changeOrigin: true,
          ws: true,
        },
        '/ws': {
          target: wsBase,
          ws: true,
        }
      };
    })(),
  },
  test: {
    include: [
      'src/**/*.test.ts',
      '../../../modules/*/web/**/*.test.ts',
    ],
  }
});
