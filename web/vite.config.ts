import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import vue from '@vitejs/plugin-vue';
import { defineConfig } from 'vitest/config';
import type { OutputAsset, OutputChunk } from 'rollup';

const webRoot = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(webRoot, '..');
const configuredOutDir = process.env.PICOLED_WEB_OUT_DIR;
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

function loadPageInputs()
{
  const generatedPageInputsPath = path.resolve(webRoot, 'build-generated/page-inputs.generated.json');
  if (!fs.existsSync(generatedPageInputsPath))
  {
    return [];
  }

  const document = JSON.parse(fs.readFileSync(generatedPageInputsPath, 'utf8'));
  return Array.isArray(document?.pages) ? document.pages : [];
}

function normalizeSlashes(value)
{
  return value.replace(/\\/g, '/');
}

function createInputKey(outputPath)
{
  return outputPath.replace(/\.html$/i, '');
}

function createBuildInputFiles(pageInputs)
{
  const buildInputRoot = path.resolve(webRoot, 'build-generated/vite-pages');
  fs.rmSync(buildInputRoot, { recursive: true, force: true });
  fs.mkdirSync(buildInputRoot, { recursive: true });

  return pageInputs.map((pageInput) => {
    const buildInputPath = path.resolve(buildInputRoot, pageInput.outputPath);
    const sourcePath = path.resolve(repoRoot, pageInput.inputPath ?? pageInput.sourcePath ?? pageInput.outputPath);

    fs.mkdirSync(path.dirname(buildInputPath), { recursive: true });
    fs.copyFileSync(sourcePath, buildInputPath);

    return {
      ...pageInput,
      buildInputPath,
    };
  });
}

function createBuildInputMap(pageInputs)
{
  return Object.fromEntries(createBuildInputFiles(pageInputs).map((pageInput) => [
    createInputKey(pageInput.outputPath),
    pageInput.buildInputPath
  ]));
}

function createDevPagePlugin(pageInputs)
{
  const routeMap = new Map();
  for (const pageInput of pageInputs)
  {
    const outputPath = normalizeSlashes(pageInput.outputPath);
    const routePath = outputPath === 'index.html'
      ? '/'
      : `/${outputPath.replace(/index\.html$/i, '')}`;
    routeMap.set(routePath, {
      entryPath: typeof pageInput.entryPath === 'string' ? pageInput.entryPath : null,
      sourcePath: pageInput.sourcePath,
    });
  }

  return {
    name: 'picoled-dev-pages',
    configureServer(server)
    {
      server.middlewares.use(async (request, response, next) => {
        const rawUrl = request.url ?? '/';
        const pathname = rawUrl.split('?')[0];
        const resolvedPath = pathname.endsWith('/') ? pathname : `${pathname}/`;
        const route = routeMap.get(resolvedPath);
        if (!route)
        {
          next();
          return;
        }

        const sourcePath = path.resolve(repoRoot, route.sourcePath);
        if (!fs.existsSync(sourcePath))
        {
          next();
          return;
        }

        let html = fs.readFileSync(sourcePath, 'utf8');
        if (route.entryPath)
        {
          const entryPath = normalizeSlashes(path.resolve(repoRoot, route.entryPath));
          html = html.replace(
            /<script\s+type=(['"])module\1\s+src=(['"])([^'"]+)\2\s*>\s*<\/script>/i,
            `<script type="module" src="/@fs/${entryPath}"></script>`
          );
        }

        const transformed = await server.transformIndexHtml(pathname, html, request.originalUrl);
        response.statusCode = 200;
        response.setHeader('Content-Type', 'text/html; charset=utf-8');
        response.end(transformed);
      });
    }
  };
}

function createHtmlOutputPathPlugin(pageInputs)
{
  const outputPaths = new Set(pageInputs.map((pageInput) => normalizeSlashes(pageInput.outputPath)));

  return {
    name: 'picoled-html-output-paths',
    generateBundle(_options, bundle)
    {
      for (const [bundleKey, entry] of Object.entries(bundle))
      {
        if (!bundleKey.endsWith('.html'))
        {
          continue;
        }

        const normalizedKey = normalizeSlashes(bundleKey);
        const outputPath = [...outputPaths].find((candidate) => normalizedKey.endsWith(candidate));
        if (typeof outputPath !== 'string' || outputPath === normalizedKey)
        {
          continue;
        }

        delete bundle[bundleKey];
        (entry as OutputAsset | OutputChunk).fileName = outputPath;
        bundle[outputPath] = entry;
      }
    }
  };
}

const pageInputs = loadPageInputs();

export default defineConfig({
  plugins: [
    vue(),
    createDevPagePlugin(pageInputs),
    createHtmlOutputPathPlugin(pageInputs),
  ],
  resolve: {
    alias: loadModuleAliases()
  },
  build: {
    outDir: buildOutDir,
    emptyOutDir: true,
    target: 'es2022',
    rollupOptions: {
      input: createBuildInputMap(pageInputs),
    }
  },
  server: {
    fs: {
      allow: [repoRoot]
    },
    proxy: {
      '/api': {
        target: 'http://picoled.local',
        changeOrigin: true,
      },
      '/ws': {
        target: 'ws://picoled.local',
        ws: true,
      }
    }
  },
  test: {
    include: [
      'src/**/*.test.ts',
      '../modules/*/web/**/*.test.ts',
    ],
  }
});
