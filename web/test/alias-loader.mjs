import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const testRoot = path.dirname(fileURLToPath(import.meta.url));
const webRoot = path.resolve(testRoot, '..');
const repoRoot = path.resolve(webRoot, '..');

function resolveExistingPath(basePath)
{
  const candidates = [
    basePath,
    `${basePath}.ts`,
    `${basePath}.js`,
    path.resolve(basePath, 'index.ts'),
    path.resolve(basePath, 'index.js'),
  ];

  for (const candidate of candidates)
  {
    if (!candidate || !path.isAbsolute(candidate) || candidate.endsWith('.css'))
    {
      continue;
    }

    try
    {
      if (fs.existsSync(candidate) && fs.statSync(candidate).isFile())
      {
        return candidate;
      }
    }
    catch
    {
      continue;
    }
  }

  return basePath;
}

function resolveShellSpecifier(specifier)
{
  if (specifier === '@shell')
  {
    return path.resolve(webRoot, 'src');
  }

  if (specifier.startsWith('@shell/'))
  {
    return path.resolve(webRoot, 'src', specifier.slice('@shell/'.length));
  }

  return null;
}

function resolveModuleSpecifier(specifier)
{
  if (!specifier.startsWith('@modules/'))
  {
    return null;
  }

  const modulePath = specifier.slice('@modules/'.length);
  const segments = modulePath.split('/').filter(Boolean);
  const moduleName = segments.shift();
  if (!moduleName)
  {
    return null;
  }

  return path.resolve(repoRoot, 'modules', moduleName, 'web', ...segments);
}

export async function resolve(specifier, context, defaultResolve)
{
  const aliasedPath = resolveShellSpecifier(specifier) ?? resolveModuleSpecifier(specifier);
  const resolvedPath = aliasedPath === null ? null : await resolveExistingPath(aliasedPath);
  if (resolvedPath !== null)
  {
    return {
      shortCircuit: true,
      url: pathToFileURL(resolvedPath).href,
    };
  }

  return defaultResolve(specifier, context, defaultResolve);
}

export async function load(url, context, defaultLoad)
{
  if (url.endsWith('.css'))
  {
    return {
      format: 'module',
      shortCircuit: true,
      source: 'export default {};',
    };
  }

  return defaultLoad(url, context, defaultLoad);
}