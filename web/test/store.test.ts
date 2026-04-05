import test from 'node:test';
import assert from 'node:assert/strict';

import { createStore } from '../src/store';


test('createStore exposes get set update and subscribe without action indirection', () => {
  const store = createStore({ count: 1 });
  const seen: number[] = [];
  const unsubscribe = store.subscribe((state) => {
    seen.push(state.count);
  });

  assert.equal(store.get().count, 1);

  store.set({ count: 2 });
  store.update((state) => ({ count: state.count + 3 }));
  unsubscribe();
  store.set({ count: 10 });

  assert.deepEqual(seen, [2, 5]);
  assert.equal(store.get().count, 10);
});