class PollingManager
{
  #scheduler;
  #timerId = null;
  #intervalMs = null;
  #callback = null;

  constructor(scheduler = globalThis)
  {
    this.#scheduler = scheduler ?? null;
  }

  get timerId()
  {
    return this.#timerId;
  }

  get intervalMs()
  {
    return this.#intervalMs;
  }

  get isActive()
  {
    return this.#timerId != null;
  }

  sync(intervalMs, callback)
  {
    if (typeof callback !== 'function')
    {
      throw new TypeError('PollingManager requires a callback function.');
    }

    if (!Number.isFinite(intervalMs) || intervalMs <= 0)
    {
      throw new RangeError('PollingManager requires a positive interval.');
    }

    if (typeof this.#scheduler?.setInterval !== 'function')
    {
      this.#callback = callback;
      this.#intervalMs = intervalMs;
      return null;
    }

    this.#callback = callback;

    if (this.#timerId != null && this.#intervalMs === intervalMs)
    {
      return this.#timerId;
    }

    this.stop();
    this.#intervalMs = intervalMs;
    this.#timerId = this.#scheduler.setInterval(() => {
      this.#callback?.();
    }, intervalMs);
    return this.#timerId;
  }

  stop()
  {
    if (this.#timerId != null && typeof this.#scheduler?.clearInterval === 'function')
    {
      this.#scheduler.clearInterval(this.#timerId);
    }

    this.#timerId = null;
    this.#intervalMs = null;
  }
}

export { PollingManager };