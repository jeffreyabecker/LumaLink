export type PollingCallback = () => void;

export interface PollingScheduler<TTimerId = ReturnType<typeof globalThis.setInterval>>
{
  setInterval?(callback: TimerHandler, delay?: number, ...args: unknown[]): TTimerId;
  clearInterval?(timerId: TTimerId): void;
  setTimeout?(callback: TimerHandler, delay?: number, ...args: unknown[]): TTimerId;
  clearTimeout?(timerId: TTimerId): void;
}

class PollingManager<TTimerId = ReturnType<typeof globalThis.setInterval>>
{
  #scheduler: PollingScheduler<TTimerId> | null;
  #timerId: TTimerId | null = null;
  #intervalMs: number | null = null;
  #callback: PollingCallback | null = null;

  constructor(scheduler: PollingScheduler<TTimerId> | null = globalThis)
  {
    this.#scheduler = scheduler ?? null;
  }

  get timerId(): TTimerId | null
  {
    return this.#timerId;
  }

  get intervalMs(): number | null
  {
    return this.#intervalMs;
  }

  get isActive(): boolean
  {
    return this.#timerId != null;
  }

  setTimeout(callback: PollingCallback, delayMs: number): TTimerId | null
  {
    if (typeof callback !== 'function')
    {
      throw new TypeError('PollingManager requires a callback function.');
    }

    if (!Number.isFinite(delayMs) || delayMs < 0)
    {
      throw new RangeError('PollingManager requires a non-negative timeout delay.');
    }

    if (typeof this.#scheduler?.setTimeout !== 'function')
    {
      return null;
    }

    return this.#scheduler.setTimeout(() => {
      callback();
    }, delayMs);
  }

  clearTimeout(timerId: TTimerId | null): void
  {
    if (timerId == null || typeof this.#scheduler?.clearTimeout !== 'function')
    {
      return;
    }

    this.#scheduler.clearTimeout(timerId);
  }

  sync(intervalMs: number, callback: PollingCallback): TTimerId | null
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

  stop(): void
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