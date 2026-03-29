import { decode } from '@msgpack/msgpack';

const RenderStreamDefaultPath = '/api/ws/render-state';
const ReconnectDelayMs = 1000;

/**
 * @typedef {Object} RenderSnapshotSegment
 * @property {string} segmentKey
 * @property {number} nextEligibleFrameIndex
 * @property {Uint8Array} pixels
 */

/**
 * @typedef {Object} RenderSnapshotFrame
 * @property {'render.snapshot'} type
 * @property {number} sequence
 * @property {Array<RenderSnapshotSegment>} segments
 */

/**
 * @typedef {Object} RenderStreamClientCallbacks
 * @property {(frame: RenderSnapshotFrame) => void=} onSnapshot
 * @property {(event: Event) => void=} onOpen
 * @property {(event: CloseEvent) => void=} onClose
 * @property {(event: Event) => void=} onError
 */

/**
 * Small websocket client for `/api/ws/render-state`.
 *
 * It auto-reconnects after disconnect unless `disconnect()` is called.
 */
export class RenderStreamClient
{
  /**
   * @param {RenderStreamClientCallbacks=} callbacks
   * @param {{ path?: string, reconnectDelayMs?: number }=} options
   */
  constructor(callbacks = {}, options = {})
  {
    this.callbacks = callbacks;
    this.path = options.path ?? RenderStreamDefaultPath;
    this.reconnectDelayMs = options.reconnectDelayMs ?? ReconnectDelayMs;

    this.socket = null;
    this.reconnectTimer = null;
    this.shouldReconnect = false;
  }

  connect()
  {
    this.shouldReconnect = true;

    if (this.socket && (this.socket.readyState === WebSocket.OPEN || this.socket.readyState === WebSocket.CONNECTING))
    {
      return;
    }

    this.clearReconnectTimer();
    this.socket = new WebSocket(this.toWebSocketUrl(this.path));
    this.socket.binaryType = 'arraybuffer';

    this.socket.addEventListener('open', (event) =>
    {
      if (typeof this.callbacks.onOpen === 'function')
      {
        this.callbacks.onOpen(event);
      }
    });

    this.socket.addEventListener('message', async (event) =>
    {
      await this.handleMessage(event.data);
    });

    this.socket.addEventListener('close', (event) =>
    {
      if (typeof this.callbacks.onClose === 'function')
      {
        this.callbacks.onClose(event);
      }

      this.socket = null;
      if (this.shouldReconnect)
      {
        this.scheduleReconnect();
      }
    });

    this.socket.addEventListener('error', (event) =>
    {
      if (typeof this.callbacks.onError === 'function')
      {
        this.callbacks.onError(event);
      }
    });
  }

  disconnect()
  {
    this.shouldReconnect = false;
    this.clearReconnectTimer();

    if (this.socket)
    {
      this.socket.close();
      this.socket = null;
    }
  }

  /**
   * @param {string} path
   */
  toWebSocketUrl(path)
  {
    const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
    return `${protocol}//${window.location.host}${path}`;
  }

  /**
   * @param {unknown} rawData
   */
  async handleMessage(rawData)
  {
    let buffer;
    if (rawData instanceof ArrayBuffer)
    {
      buffer = rawData;
    }
    else if (rawData instanceof Blob)
    {
      buffer = await rawData.arrayBuffer();
    }
    else
    {
      return;
    }

    let parsed;
    try
    {
      parsed = decode(new Uint8Array(buffer));
    }
    catch
    {
      return;
    }

    if (!parsed || typeof parsed !== 'object' || parsed.type !== 'render.snapshot')
    {
      return;
    }

    if (typeof this.callbacks.onSnapshot === 'function')
    {
      this.callbacks.onSnapshot(parsed);
    }
  }

  scheduleReconnect()
  {
    this.clearReconnectTimer();
    this.reconnectTimer = window.setTimeout(() =>
    {
      this.connect();
    }, this.reconnectDelayMs);
  }

  clearReconnectTimer()
  {
    if (this.reconnectTimer !== null)
    {
      window.clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
  }
}

/**
 * Convenience creator for simple use sites.
 * @param {RenderStreamClientCallbacks=} callbacks
 * @param {{ path?: string, reconnectDelayMs?: number }=} options
 * @returns {RenderStreamClient}
 */
export function createRenderStreamClient(callbacks = {}, options = {})
{
  return new RenderStreamClient(callbacks, options);
}
