import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const scriptDir = path.dirname(fileURLToPath(import.meta.url));
const webRoot = path.resolve(scriptDir, '..');
const postcssEntryPath = path.resolve(webRoot, 'node_modules', 'postcss', 'lib', 'postcss.mjs');
const brokenImport = "import postcss from './postcss'";
const fixedImport = "import postcss from './postcss.js'";

if (!fs.existsSync(postcssEntryPath))
{
  process.exit(0);
}

const source = fs.readFileSync(postcssEntryPath, 'utf8');
if (!source.includes(brokenImport))
{
  process.exit(0);
}

fs.writeFileSync(postcssEntryPath, source.replace(brokenImport, fixedImport), 'utf8');
console.log('[fix-postcss-esm] patched postcss.mjs');