export type JsonSchema = Record<string, unknown>;

export interface JsonSchemaOption
{
    label: string;
    value: string | number | boolean;
}

function isRecord(value: unknown): value is Record<string, unknown>
{
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

export function isJsonSchema(value: unknown): value is JsonSchema
{
    return isRecord(value);
}

export function readSchemaProperties(schema: unknown): Record<string, JsonSchema>
{
    if (!isRecord(schema) || !isRecord(schema.properties))
    {
        return {};
    }

    return Object.fromEntries(
        Object.entries(schema.properties)
            .filter(([, value]) => isRecord(value))
            .map(([key, value]) => [key, value]),
    );
}

export function readSchemaRequired(schema: unknown): Array<string>
{
    if (!isRecord(schema) || !Array.isArray(schema.required))
    {
        return [];
    }

    return schema.required.filter((value): value is string => typeof value === 'string');
}

export function readSchemaTitle(schema: unknown, fallback: string): string
{
    return isRecord(schema) && typeof schema.title === 'string' && schema.title.trim().length > 0
        ? schema.title
        : fallback;
}

export function readSchemaDescription(schema: unknown): string
{
    return isRecord(schema) && typeof schema.description === 'string' ? schema.description : '';
}

export function readSchemaDefault(schema: unknown): unknown
{
    return isRecord(schema) ? schema.default : undefined;
}

export function readSchemaIcon(schema: unknown): string | undefined
{
    return isRecord(schema) && typeof schema['x-ui-icon'] === 'string' && schema['x-ui-icon'].trim().length > 0
        ? schema['x-ui-icon']
        : undefined;
}

export function readSchemaOptions(schema: unknown): Array<JsonSchemaOption>
{
    if (!isRecord(schema))
    {
        return [];
    }

    if (Array.isArray(schema.oneOf))
    {
        return schema.oneOf
            .filter(isRecord)
            .filter((option) => option.const !== undefined)
            .map((option) => ({
                label: typeof option.title === 'string' && option.title.trim().length > 0 ? option.title : String(option.const),
                value: option.const as string | number | boolean,
            }));
    }

    if (Array.isArray(schema.enum))
    {
        return schema.enum.map((value) => ({
            label: String(value),
            value: value as string | number | boolean,
        }));
    }

    return [];
}

export function inferSchemaValueType(schema: unknown): 'boolean' | 'integer' | 'number' | 'string' | 'unknown'
{
    if (!isRecord(schema))
    {
        return 'unknown';
    }

    if (schema.type === 'boolean' || schema.type === 'integer' || schema.type === 'number' || schema.type === 'string')
    {
        return schema.type;
    }

    const fallback = readSchemaOptions(schema)[0]?.value;
    if (typeof fallback === 'boolean')
    {
        return 'boolean';
    }

    if (typeof fallback === 'number')
    {
        return Number.isInteger(fallback) ? 'integer' : 'number';
    }

    if (typeof fallback === 'string')
    {
        return 'string';
    }

    return 'unknown';
}

export function inferSchemaControlKind(schema: unknown): 'select' | 'boolean' | 'number' | 'text'
{
    if (readSchemaOptions(schema).length > 0)
    {
        return 'select';
    }

    const valueType = inferSchemaValueType(schema);
    if (valueType === 'boolean')
    {
        return 'boolean';
    }

    if (valueType === 'integer' || valueType === 'number')
    {
        return 'number';
    }

    return 'text';
}

export function schemaParameterCount(schema: unknown): number
{
    return Object.keys(readSchemaProperties(schema)).length;
}