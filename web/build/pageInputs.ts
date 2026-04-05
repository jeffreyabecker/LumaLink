import fs from 'node:fs';
import path from 'node:path';

function normalizeSlashes(value)
{
  return value.split(path.sep).join('/');
}

function createRouteVariants(outputPath)
{
  if (outputPath === 'index.html')
  {
    return ['/', '/index.html'];
  }

  if (outputPath.endsWith('/index.html'))
  {
    const prefix = `/${outputPath.slice(0, -'/index.html'.length)}`;
    return [prefix, `${prefix}/`, `${prefix}/index.html`];
  }

  return [`/${outputPath}`];
}

function createInputKey(outputPath)
{
  return outputPath.endsWith('.html')
    ? outputPath.slice(0, -'.html'.length)
    : outputPath;
}

export function toPublicRoute(outputPath)
{
  if (outputPath === 'index.html')
  {
    return '/';
  }

  if (outputPath.endsWith('/index.html'))
  {
    return `/${outputPath.slice(0, -'/index.html'.length)}/`;
  }

  return `/${outputPath}`;
}

function isRelativeAssetUrl(value)
{
  return !(
    value.startsWith('/')
    || value.startsWith('#')
    || value.startsWith('data:')
    || value.startsWith('http:')
    || value.startsWith('https:')
    || value.startsWith('mailto:')
    || value.startsWith('javascript:')
  );
}

function rewriteRelativeAssetUrls(html, oldFileName, newFileName)
{
  const oldDir = path.posix.dirname(normalizeSlashes(oldFileName));
  const newDir = path.posix.dirname(normalizeSlashes(newFileName));

  return html.replace(/((?:src|href)=["'])([^"']+)(["'])/g, (_match, prefix, value, suffix) => {
    if (!isRelativeAssetUrl(value))
    {
      return `${prefix}${value}${suffix}`;
    }

    const resolvedTarget = path.posix.normalize(path.posix.join(oldDir, value));
    const nextValue = path.posix.relative(newDir, resolvedTarget) || './';
    return `${prefix}${nextValue}${suffix}`;
  });
}

export function loadPageInputs({ webRoot, repoRoot })
{
  const generatedPageInputsPath = path.resolve(webRoot, 'build-generated/page-inputs.generated.json');
  if (!fs.existsSync(generatedPageInputsPath))
  {
    return [];
  }

  const document = JSON.parse(fs.readFileSync(generatedPageInputsPath, 'utf8'));
  const pages = document?.pages ?? [];
  return pages.map((page) => ({
    ...page,
    sourcePath: path.resolve(repoRoot, page.sourcePath),
    inputPath: path.resolve(repoRoot, page.inputPath),
    outputPath: normalizeSlashes(page.outputPath),
    routePath: toPublicRoute(normalizeSlashes(page.outputPath)),
    routePaths: createRouteVariants(normalizeSlashes(page.outputPath))
  }));
}

export function createBuildInputMap(pageInputs)
{
  return Object.fromEntries(
    pageInputs.map((pageInput) => [createInputKey(pageInput.outputPath), pageInput.inputPath])
  );
}

export function createModulePageDevServerPlugin({ pageInputs })
{
  const pageByRoute = new Map();
  for (const pageInput of pageInputs)
  {
    for (const routePath of pageInput.routePaths)
    {
      pageByRoute.set(routePath, pageInput);
    }
  }

  return {
    name: 'picoled-module-page-dev-server',
    configureServer(server)
    {
      server.middlewares.use(async (req, res, next) => {
        if (req.method !== 'GET' && req.method !== 'HEAD')
        {
          next();
          return;
        }

        const requestUrl = new URL(req.url ?? '/', 'http://localhost');
        const pageInput = pageByRoute.get(requestUrl.pathname);
        if (!pageInput)
        {
          next();
          return;
        }

        const html = fs.readFileSync(pageInput.sourcePath, 'utf8');
        const transformedHtml = await server.transformIndexHtml(requestUrl.pathname, html, req.originalUrl);
        res.statusCode = 200;
        res.setHeader('Content-Type', 'text/html; charset=utf-8');
        res.end(transformedHtml);
      });
    }
  };
}

export function createGeneratedPageOutputPlugin({ pageInputs, outputRoot })
{
  return {
    name: 'picoled-generated-page-output',
    writeBundle()
    {
      for (const pageInput of pageInputs)
      {
        const generatedFileName = normalizeSlashes(`build-generated/pages/${pageInput.outputPath}`);
        const generatedFilePath = path.resolve(outputRoot, generatedFileName);
        if (!fs.existsSync(generatedFilePath))
        {
          continue;
        }

        const desiredFileName = normalizeSlashes(pageInput.outputPath);
        const desiredFilePath = path.resolve(outputRoot, desiredFileName);
        fs.mkdirSync(path.dirname(desiredFilePath), { recursive: true });

        const html = fs.readFileSync(generatedFilePath, 'utf8');
        const rewrittenHtml = rewriteRelativeAssetUrls(html, generatedFileName, desiredFileName);
        fs.writeFileSync(desiredFilePath, rewrittenHtml, 'utf8');
        fs.unlinkSync(generatedFilePath);
      }

      const generatedPagesRoot = path.resolve(outputRoot, 'build-generated/pages');
      if (fs.existsSync(generatedPagesRoot))
      {
        fs.rmSync(generatedPagesRoot, { recursive: true, force: true });
      }

      const generatedRoot = path.resolve(outputRoot, 'build-generated');
      if (fs.existsSync(generatedRoot) && fs.readdirSync(generatedRoot).length === 0)
      {
        fs.rmSync(generatedRoot, { recursive: true, force: true });
      }
    }
  };
}