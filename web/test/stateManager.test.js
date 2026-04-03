import test from 'node:test';
import assert from 'node:assert/strict';

import {
  ActionDispatchEvent,
  ActionErrorEvent,
  ActionStartEvent,
  StateManager,
} from '../src/stateManager.js';

test('StateManager keeps synchronous actions synchronous while emitting start and dispatch events', () => {
  const manager = new StateManager({ count: 1 }, {
    increment(state, payload)
    {
      return {
        ...state,
        count: state.count + payload.amount,
      };
    },
  });
  const events = [];

  manager.addStartListener((event) => events.push(event));
  manager.addListener((event) => events.push(event));

  const result = manager.dispatch('increment', { amount: 2 });

  assert.equal(result.count, 3);
  assert.equal(manager.state.count, 3);
  assert.equal(manager.status, 'resting');
  assert.equal(events.length, 2);
  assert.ok(events[0] instanceof ActionStartEvent);
  assert.ok(events[1] instanceof ActionDispatchEvent);
  assert.equal(events[0].actionKey, 'increment');
  assert.equal(events[1].previousState.count, 1);
  assert.equal(events[1].state.count, 3);
});

test('StateManager resolves async actions with start and dispatch lifecycle events', async () => {
  let resolveAction;
  const manager = new StateManager({ value: 'initial' }, {
    load(state, payload)
    {
      return new Promise((resolve) => {
        resolveAction = () => resolve({
          ...state,
          value: payload.value,
        });
      });
    },
  });
  const events = [];

  manager.addStartListener((event) => events.push(event));
  manager.addListener((event) => events.push(event));

  const pendingResult = manager.dispatch('load', { value: 'resolved' });

  assert.equal(manager.status, 'processing');
  assert.equal(events.length, 1);
  assert.ok(events[0] instanceof ActionStartEvent);

  resolveAction();
  const result = await pendingResult;

  assert.equal(result.value, 'resolved');
  assert.equal(manager.state.value, 'resolved');
  assert.equal(manager.status, 'resting');
  assert.equal(events.length, 2);
  assert.ok(events[1] instanceof ActionDispatchEvent);
  assert.equal(events[1].previousState.value, 'initial');
  assert.equal(events[1].state.value, 'resolved');
});

test('StateManager drops stale async completions when newer dispatches have already advanced state', async () => {
  let resolveFirst;
  const manager = new StateManager({ value: 'initial' }, {
    slow(state, payload)
    {
      return new Promise((resolve) => {
        resolveFirst = () => resolve({
          ...state,
          value: payload.value,
        });
      });
    },
    fast(state, payload)
    {
      return {
        ...state,
        value: payload.value,
      };
    },
  });
  const dispatchEvents = [];

  manager.addListener((event) => dispatchEvents.push(event));

  const staleResult = manager.dispatch('slow', { value: 'stale' });
  const currentResult = manager.dispatch('fast', { value: 'current' });

  assert.equal(currentResult.value, 'current');
  assert.equal(manager.state.value, 'current');

  resolveFirst();
  const resolvedStaleResult = await staleResult;

  assert.equal(resolvedStaleResult.value, 'current');
  assert.equal(manager.state.value, 'current');
  assert.equal(dispatchEvents.length, 1);
  assert.equal(dispatchEvents[0].actionKey, 'fast');
});

test('StateManager emits error lifecycle events for rejected async actions', async () => {
  const manager = new StateManager({ value: 'initial' }, {
    failAsync()
    {
      return Promise.reject(new Error('boom'));
    },
  });
  const errors = [];

  manager.addErrorListener((event) => errors.push(event));

  await assert.rejects(() => manager.dispatch('failAsync'), /boom/);

  assert.equal(errors.length, 1);
  assert.ok(errors[0] instanceof ActionErrorEvent);
  assert.equal(errors[0].actionKey, 'failAsync');
  assert.equal(errors[0].previousState.value, 'initial');
  assert.equal(errors[0].state.value, 'initial');
  assert.equal(manager.state.value, 'initial');
  assert.equal(manager.status, 'error');
});