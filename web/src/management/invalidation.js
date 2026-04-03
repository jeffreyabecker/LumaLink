const ManagementInvalidationEventType = 'managementInvalidation';

function normalizeString(value)
{
  return String(value || '').trim();
}

function normalizeStringList(values)
{
  if (!Array.isArray(values))
  {
    return [];
  }

  return [...new Set(values.map((value) => normalizeString(value)).filter(Boolean))];
}

function normalizeInvalidation(invalidation = {})
{
  return {
    scope: normalizeString(invalidation.scope),
    reason: normalizeString(invalidation.reason),
    keys: normalizeStringList(invalidation.keys),
    sourceId: normalizeString(invalidation.sourceId),
    metadata: invalidation.metadata && typeof invalidation.metadata === 'object'
      ? { ...invalidation.metadata }
      : {},
  };
}

export class ManagementInvalidationEvent extends Event
{
  static type = ManagementInvalidationEventType;

  constructor(invalidation)
  {
    const normalized = normalizeInvalidation(invalidation);
    super(ManagementInvalidationEvent.type);

    this.invalidation = normalized;
    this.scope = normalized.scope;
    this.reason = normalized.reason;
    this.keys = normalized.keys;
    this.sourceId = normalized.sourceId;
    this.metadata = normalized.metadata;
  }
}

export function createManagementInvalidationChannel()
{
  return new EventTarget();
}

export function matchesManagementInvalidation(invalidation, filter = {})
{
  const normalized = normalizeInvalidation(invalidation);
  const scopes = normalizeStringList(filter.scopes ?? (filter.scope ? [filter.scope] : []));
  const reasons = normalizeStringList(filter.reasons ?? (filter.reason ? [filter.reason] : []));
  const ignoredSourceIds = normalizeStringList(filter.ignoredSourceIds ?? (filter.ignoredSourceId ? [filter.ignoredSourceId] : []));

  if (scopes.length > 0 && !scopes.includes(normalized.scope))
  {
    return false;
  }

  if (reasons.length > 0 && !reasons.includes(normalized.reason))
  {
    return false;
  }

  if (ignoredSourceIds.length > 0 && ignoredSourceIds.includes(normalized.sourceId))
  {
    return false;
  }

  if (typeof filter.predicate === 'function' && !filter.predicate(normalized))
  {
    return false;
  }

  return true;
}

export function publishManagementInvalidation(channel, invalidation)
{
  if (!(channel instanceof EventTarget))
  {
    return normalizeInvalidation(invalidation);
  }

  const event = new ManagementInvalidationEvent(invalidation);
  channel.dispatchEvent(event);
  return event.invalidation;
}

export function subscribeToManagementInvalidation(channel, filter, listener)
{
  if (!(channel instanceof EventTarget) || typeof listener !== 'function')
  {
    return () => {};
  }

  const handler = (event) => {
    if (!(event instanceof ManagementInvalidationEvent))
    {
      return;
    }

    if (!matchesManagementInvalidation(event.invalidation, filter))
    {
      return;
    }

    listener(event);
  };

  channel.addEventListener(ManagementInvalidationEvent.type, handler);
  return () => channel.removeEventListener(ManagementInvalidationEvent.type, handler);
}

export const defaultManagementInvalidationChannel = createManagementInvalidationChannel();