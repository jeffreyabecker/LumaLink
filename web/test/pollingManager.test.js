import test from 'node:test';
import assert from 'node:assert/strict';

import { PollingManager } from '../src/pollingManager.js';

function createSchedulerStub()
{
  return {
    nextTimerId: 1,
    cleared: [],
    intervalMs: null,
    handler: null,
    setInterval(handler, intervalMs)
    {
      this.handler = handler;
      this.intervalMs = intervalMs;
      return this.nextTimerId++;
    },
    clearInterval(timerId)
    {
      this.cleared.push(timerId);
    },
  };
}

test('PollingManager starts polling and exposes active timer state', () => {
  const scheduler = createSchedulerStub();
  const manager = new PollingManager(scheduler);
  let tickCount = 0;

  const timerId = manager.sync(15000, () => {
    tickCount += 1;
  });

  assert.equal(timerId, 1);
  assert.equal(manager.timerId, 1);
  assert.equal(manager.intervalMs, 15000);
  assert.equal(manager.isActive, true);

  scheduler.handler();
  assert.equal(tickCount, 1);
});

test('PollingManager reuses the active timer when the interval is unchanged', () => {
  const scheduler = createSchedulerStub();
  const manager = new PollingManager(scheduler);

  const firstTimerId = manager.sync(15000, () => {});
  const secondTimerId = manager.sync(15000, () => {});

  assert.equal(firstTimerId, 1);
  assert.equal(secondTimerId, 1);
  assert.deepEqual(scheduler.cleared, []);
});

test('PollingManager replaces the active timer when the interval changes', () => {
  const scheduler = createSchedulerStub();
  const manager = new PollingManager(scheduler);

  manager.sync(15000, () => {});
  const secondTimerId = manager.sync(5000, () => {});

  assert.deepEqual(scheduler.cleared, [1]);
  assert.equal(secondTimerId, 2);
  assert.equal(manager.timerId, 2);
  assert.equal(manager.intervalMs, 5000);
});

test('PollingManager stops the active timer and clears local state', () => {
  const scheduler = createSchedulerStub();
  const manager = new PollingManager(scheduler);

  manager.sync(15000, () => {});
  manager.stop();

  assert.deepEqual(scheduler.cleared, [1]);
  assert.equal(manager.timerId, null);
  assert.equal(manager.intervalMs, null);
  assert.equal(manager.isActive, false);
});