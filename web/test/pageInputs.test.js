import test from 'node:test';
import assert from 'node:assert/strict';

import { createBuildInputMap } from '../build/pageInputs.js';


test('createBuildInputMap preserves nested module page output paths', () => {
  const inputMap = createBuildInputMap([
    {
      outputPath: 'index.html',
      inputPath: 'C:/repo/web/build-generated/pages/index.html'
    },
    {
      outputPath: 'device/index.html',
      inputPath: 'C:/repo/web/build-generated/pages/device/index.html'
    }
  ]);

  assert.deepEqual(inputMap, {
    index: 'C:/repo/web/build-generated/pages/index.html',
    'device/index': 'C:/repo/web/build-generated/pages/device/index.html'
  });
});