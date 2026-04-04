export function toTitleCase(value)
{
  return String(value || '')
    .split(/[-_]/)
    .filter(Boolean)
    .map((segment) => segment.charAt(0).toUpperCase() + segment.slice(1))
    .join(' ');
}

export function cloneValue(value)
{
  if (Array.isArray(value))
  {
    return value.map((entry) => cloneValue(entry));
  }

  if (value && typeof value === 'object')
  {
    return Object.fromEntries(Object.entries(value).map(([key, entry]) => [key, cloneValue(entry)]));
  }

  return value;
}

export function firstDefined(...values)
{
  for (const value of values)
  {
    if (value !== undefined && value !== null)
    {
      return value;
    }
  }

  return undefined;
}

export function toKebabCase(value)
{
  return String(value || '')
    .trim()
    .replace(/([a-z0-9])([A-Z])/g, '$1-$2')
    .replace(/[^a-zA-Z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .toLowerCase();
}

export function fallbackFieldDescription(label, type)
{
  if (type === 'boolean')
  {
    return `Toggle ${label.toLowerCase()}.`;
  }

  return `Configure ${label.toLowerCase()}.`;
}