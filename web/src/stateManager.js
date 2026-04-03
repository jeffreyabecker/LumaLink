
class ActionStartEvent extends Event
{
    static type = 'actionStart';

    constructor(actionKey, payload, state, dispatchId)
    {
        super(ActionStartEvent.type);

        this.actionKey = actionKey;
        this.payload = payload;
        this.state = state;
        this.dispatchId = dispatchId;
    }
}

class ActionDispatchEvent extends Event
{
    static type = 'actionDispatch';

    constructor(actionKey, payload, previousState, newState, dispatchId)
    {
        super(ActionDispatchEvent.type);

        this.actionKey = actionKey;
        this.payload = payload;
        this.previousState = previousState;
        this.state = newState;
        this.dispatchId = dispatchId;
    }
}

class ActionErrorEvent extends Event
{
    static type = 'actionError';

    constructor(actionKey, payload, previousState, state, error, dispatchId)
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

function deepClone(value)
{
    if (typeof globalThis.structuredClone === 'function')
    {
        return globalThis.structuredClone(value);
    }

    return JSON.parse(JSON.stringify(value));
}

function createReadonlyView(value, cache = new WeakMap())
{
    if (!value || typeof value !== 'object')
    {
        return value;
    }

    if (cache.has(value))
    {
        return cache.get(value);
    }

    const readonlyView = new Proxy(value, {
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

    cache.set(value, readonlyView);
    return readonlyView;
}

function isPromiseLike(value)
{
    return value != null && typeof value.then === 'function';
}

// actions is a map <string, function(state:any, payload:any, actionKey:string): any>
class StateManager extends EventTarget
{
    #state = {};
    #actions = {};
    #pendingDispatchCount = 0;
    #dispatchSequence = 0;
    #latestStartedDispatchId = 0;

    constructor(state, actions)
    {
        super();
        this.#actions = actions ?? {};
        this.#state = state ?? {};
        this.status = 'resting';
    }

    get state()
    {
        return createReadonlyView(this.#state);
    }

    dispatch(actionKey, payload)
    {
        if (typeof this.#actions[actionKey] !== 'function')
    {
            console.error(`Action '${actionKey}' doesn't exist.`);
            return false;
    }

        const dispatchId = this.#beginDispatch(actionKey, payload);
        const previousState = this.state;

        try
    {
            const result = this.#actions[actionKey](deepClone(this.#state), payload, actionKey);

            if (isPromiseLike(result))
            {
                return result.then(
                    (nextState) => this.#commitDispatch(actionKey, payload, previousState, nextState, dispatchId),
                    (error) => this.#failDispatch(actionKey, payload, previousState, error, dispatchId)
                );
            }

            return this.#commitDispatch(actionKey, payload, previousState, result, dispatchId);
    }
        catch (error)
    {
            return this.#failDispatch(actionKey, payload, previousState, error, dispatchId);
    }
    }

    addActionListener(actionKey, listener)
    {
        this.addEventListener(ActionDispatchEvent.type, (event) =>
    {
            if (event.actionKey === actionKey)
            {
                listener(event);
            }
        });
    }

    addListener(listener)
    {
        this.addEventListener(ActionDispatchEvent.type, listener);
    }

    addStartListener(listener)
    {
        this.addEventListener(ActionStartEvent.type, listener);
    }

    addErrorListener(listener)
    {
        this.addEventListener(ActionErrorEvent.type, listener);
    }

    #beginDispatch(actionKey, payload)
    {
        const dispatchId = ++this.#dispatchSequence;
        this.#latestStartedDispatchId = dispatchId;
        this.#pendingDispatchCount += 1;
        this.status = 'processing';
        this.dispatchEvent(new ActionStartEvent(actionKey, payload, this.state, dispatchId));
        return dispatchId;
    }

    #commitDispatch(actionKey, payload, previousState, nextState, dispatchId)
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

    #failDispatch(actionKey, payload, previousState, error, dispatchId)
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

    #updateStatusAfterSettlement(hasError)
    {
        if (this.#pendingDispatchCount > 0)
        {
            this.status = 'processing';
            return;
        }

        this.status = hasError ? 'error' : 'resting';
    }
}

export { ActionDispatchEvent, ActionErrorEvent, ActionStartEvent, StateManager };