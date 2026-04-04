
export type StateManagerStatus = 'resting' | 'processing' | 'error';

export type DeepReadonly<TValue> = TValue extends (...args: never[]) => unknown
    ? TValue
    : TValue extends object
        ? { readonly [TKey in keyof TValue]: DeepReadonly<TValue[TKey]> }
        : TValue;

export type StateAction<TState, TPayload = unknown> = (
    state: TState,
    payload: TPayload,
    actionKey: string,
) => TState | Promise<TState>;

export type StateActionMap<TState> = Record<string, StateAction<TState, unknown>>;

type StatePayload<TActions extends StateActionMap<TState>, TState, TKey extends Extract<keyof TActions, string>> =
    TActions[TKey] extends StateAction<TState, infer TPayload> ? TPayload : never;

function deepClone<TValue>(value: TValue): TValue
{
    if (typeof globalThis.structuredClone === 'function')
    {
        return globalThis.structuredClone(value);
    }

    return JSON.parse(JSON.stringify(value)) as TValue;
}

function createReadonlyView<TValue>(value: TValue, cache = new WeakMap<object, object>()): DeepReadonly<TValue>
{
    if (!value || typeof value !== 'object')
    {
        return value as DeepReadonly<TValue>;
    }

    const objectValue = value as object;
    const cachedView = cache.get(objectValue);
    if (cachedView)
    {
        return cachedView as DeepReadonly<TValue>;
    }

    const readonlyView = new Proxy(objectValue, {
        get(target, property)
        {
            return createReadonlyView(Reflect.get(target, property), cache);
        },
        set()
        {
            throw new TypeError('StateManager state is readonly. Use an action to change state.');
        },
        deleteProperty()
        {
            throw new TypeError('StateManager state is readonly. Use an action to change state.');
        },
        defineProperty()
        {
            throw new TypeError('StateManager state is readonly. Use an action to change state.');
        },
    });

    cache.set(objectValue, readonlyView);
    return readonlyView as DeepReadonly<TValue>;
}

function isPromiseLike<TValue>(value: unknown): value is PromiseLike<TValue>
{
    return value != null && typeof (value as PromiseLike<TValue>).then === 'function';
}

export class ActionStartEvent<TActionKey extends string = string, TPayload = unknown, TState = unknown> extends Event
{
    static type = 'actionStart';

    readonly actionKey: TActionKey;
    readonly payload: TPayload;
    readonly state: TState;
    readonly dispatchId: number;

    constructor(actionKey: TActionKey, payload: TPayload, state: TState, dispatchId: number)
    {
        super(ActionStartEvent.type);

        this.actionKey = actionKey;
        this.payload = payload;
        this.state = state;
        this.dispatchId = dispatchId;
    }
}

export class ActionDispatchEvent<TActionKey extends string = string, TPayload = unknown, TState = unknown> extends Event
{
    static type = 'actionDispatch';

    readonly actionKey: TActionKey;
    readonly payload: TPayload;
    readonly previousState: TState;
    readonly state: TState;
    readonly dispatchId: number;

    constructor(actionKey: TActionKey, payload: TPayload, previousState: TState, newState: TState, dispatchId: number)
    {
        super(ActionDispatchEvent.type);

        this.actionKey = actionKey;
        this.payload = payload;
        this.previousState = previousState;
        this.state = newState;
        this.dispatchId = dispatchId;
    }
}

export class ActionErrorEvent<TActionKey extends string = string, TPayload = unknown, TState = unknown> extends Event
{
    static type = 'actionError';

    readonly actionKey: TActionKey;
    readonly payload: TPayload;
    readonly previousState: TState;
    readonly state: TState;
    readonly error: unknown;
    readonly dispatchId: number;

    constructor(actionKey: TActionKey, payload: TPayload, previousState: TState, state: TState, error: unknown, dispatchId: number)
    {
        super(ActionErrorEvent.type);

        this.actionKey = actionKey;
        this.payload = payload;
        this.previousState = previousState;
        this.state = state;
        this.error = error;
        this.dispatchId = dispatchId;
    }
}

export class StateManager<
    TState extends object = Record<string, unknown>,
    TActions extends StateActionMap<TState> = StateActionMap<TState>,
> extends EventTarget
{
    #state: TState;
    #actions: Partial<TActions>;
    #pendingDispatchCount = 0;
    #dispatchSequence = 0;
    #latestStartedDispatchId = 0;

    status: StateManagerStatus;

    constructor(state: TState, actions: Partial<TActions> = {})
    {
        super();
        this.#actions = actions;
        this.#state = state;
        this.status = 'resting';
    }

    get state(): DeepReadonly<TState>
    {
        return createReadonlyView(this.#state);
    }

    dispatch<TKey extends Extract<keyof TActions, string>>(
        actionKey: TKey,
        payload: StatePayload<TActions, TState, TKey>,
    ): DeepReadonly<TState> | Promise<DeepReadonly<TState>> | false
    {
        const action = this.#actions[actionKey];
        if (typeof action !== 'function')
        {
            console.error(`Action '${actionKey}' doesn't exist.`);
            return false;
        }

        const dispatchId = this.#beginDispatch(actionKey, payload);
        const previousState = this.state;

        try
        {
            const result = action(deepClone(this.#state), payload, actionKey);

            if (isPromiseLike<TState>(result))
            {
                return result.then(
                    (nextState) => this.#commitDispatch(actionKey, payload, previousState, nextState, dispatchId),
                    (error) => this.#failDispatch(actionKey, payload, previousState, error, dispatchId),
                );
            }

            return this.#commitDispatch(actionKey, payload, previousState, result, dispatchId);
        }
        catch (error)
        {
            return this.#failDispatch(actionKey, payload, previousState, error, dispatchId);
        }
    }

    addActionListener<TKey extends Extract<keyof TActions, string>>(
        actionKey: TKey,
        listener: (event: ActionDispatchEvent<TKey, StatePayload<TActions, TState, TKey>, DeepReadonly<TState>>) => void,
    ): void
    {
        this.addEventListener(ActionDispatchEvent.type, (event) => {
            const actionEvent = event as ActionDispatchEvent<TKey, StatePayload<TActions, TState, TKey>, DeepReadonly<TState>>;
            if (actionEvent.actionKey === actionKey)
            {
                listener(actionEvent);
            }
        });
    }

    addListener(listener: (event: ActionDispatchEvent<string, unknown, DeepReadonly<TState>>) => void): void
    {
        this.addEventListener(ActionDispatchEvent.type, listener as EventListener);
    }

    addStartListener(listener: (event: ActionStartEvent<string, unknown, DeepReadonly<TState>>) => void): void
    {
        this.addEventListener(ActionStartEvent.type, listener as EventListener);
    }

    addErrorListener(listener: (event: ActionErrorEvent<string, unknown, DeepReadonly<TState>>) => void): void
    {
        this.addEventListener(ActionErrorEvent.type, listener as EventListener);
    }

    #beginDispatch<TKey extends Extract<keyof TActions, string>>(actionKey: TKey, payload: StatePayload<TActions, TState, TKey>): number
    {
        const dispatchId = ++this.#dispatchSequence;
        this.#latestStartedDispatchId = dispatchId;
        this.#pendingDispatchCount += 1;
        this.status = 'processing';
        this.dispatchEvent(new ActionStartEvent(actionKey, payload, this.state, dispatchId));
        return dispatchId;
    }

    #commitDispatch<TKey extends Extract<keyof TActions, string>>(
        actionKey: TKey,
        payload: StatePayload<TActions, TState, TKey>,
        previousState: DeepReadonly<TState>,
        nextState: TState,
        dispatchId: number,
    ): DeepReadonly<TState>
    {
        try
        {
            if (dispatchId !== this.#latestStartedDispatchId)
            {
                return this.state;
            }

            this.#state = nextState;
            const currentState = this.state;
            this.dispatchEvent(new ActionDispatchEvent(actionKey, payload, previousState, currentState, dispatchId));
            return currentState;
        }
        finally
        {
            this.#pendingDispatchCount -= 1;
            this.#updateStatusAfterSettlement(false);
        }
    }

    #failDispatch<TKey extends Extract<keyof TActions, string>>(
        actionKey: TKey,
        payload: StatePayload<TActions, TState, TKey>,
        previousState: DeepReadonly<TState>,
        error: unknown,
        dispatchId: number,
    ): never
    {
        try
        {
            this.dispatchEvent(new ActionErrorEvent(actionKey, payload, previousState, this.state, error, dispatchId));
        }
        finally
        {
            this.#pendingDispatchCount -= 1;
            this.#updateStatusAfterSettlement(true);
        }

        throw error;
    }

    #updateStatusAfterSettlement(hasError: boolean): void
    {
        if (this.#pendingDispatchCount > 0)
        {
            this.status = 'processing';
            return;
        }

        this.status = hasError ? 'error' : 'resting';
    }
}