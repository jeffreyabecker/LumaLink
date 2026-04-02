import { createRenderStreamClient } from '@modules/render_stream/renderStreamClient.js';

function updateText(node, value)
{
  if (node)
  {
    node.textContent = value;
  }
}

function renderSegments(root, segments)
{
  const segmentList = root.querySelector('[data-field="segment-list"]');
  const segmentTemplate = document.getElementById('render-stream-segment-template');
  if (!(segmentList instanceof HTMLUListElement) || !(segmentTemplate instanceof HTMLTemplateElement))
  {
    return;
  }

  segmentList.replaceChildren();

  for (const segment of segments)
  {
    const fragment = segmentTemplate.content.cloneNode(true);
    const item = fragment.firstElementChild;
    if (!(item instanceof HTMLElement))
    {
      continue;
    }

    updateText(item.querySelector('[data-field="segment-key"]'), segment.segmentKey || 'unknown');

    const pixelCount = Array.isArray(segment.pixels) || segment.pixels instanceof Uint8Array
      ? segment.pixels.length
      : 0;
    updateText(
      item.querySelector('[data-field="segment-summary"]'),
      ` next frame ${segment.nextEligibleFrameIndex ?? '-'}, ${pixelCount} bytes`
    );

    segmentList.append(item);
  }
}

function initializeRenderStreamPage()
{
  const pageRoot = document.querySelector('[data-render-stream-page]');
  if (!(pageRoot instanceof HTMLElement))
  {
    return;
  }

  const connectionState = pageRoot.querySelector('[data-field="connection-state"]');
  const sequence = pageRoot.querySelector('[data-field="sequence"]');
  const segmentCount = pageRoot.querySelector('[data-field="segment-count"]');

  const client = createRenderStreamClient({
    onOpen()
    {
      updateText(connectionState, 'Connected');
    },
    onClose()
    {
      updateText(connectionState, 'Disconnected');
    },
    onError()
    {
      updateText(connectionState, 'Error');
    },
    onSnapshot(frame)
    {
      const segments = Array.isArray(frame?.segments) ? frame.segments : [];
      updateText(sequence, String(frame?.sequence ?? '-'));
      updateText(segmentCount, String(segments.length));
      renderSegments(pageRoot, segments);
    }
  });

  pageRoot.hidden = false;
  client.connect();

  window.addEventListener('beforeunload', () =>
  {
    client.disconnect();
  }, { once: true });
}

if (document.readyState === 'loading')
{
  document.addEventListener('DOMContentLoaded', initializeRenderStreamPage, { once: true });
}
else
{
  initializeRenderStreamPage();
}