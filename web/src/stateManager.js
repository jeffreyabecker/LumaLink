
class ActionDispatchEvent extends Event
{
    static type = 'actionDispatch';

    constructor(actionKey, payload, previousState, newState)
    {
        super(ActionDispatchEvent.type);

        this.actionKey = actionKey;
        this.payload = payload;
        this.previousState = previousState;
        this.state = newState;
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
            throw new TypeError('StateManager state is readonly. Use a mutation to change state.');
        },
        deleteProperty()
        {
            throw new TypeError('StateManager state is readonly. Use a mutation to change state.');
        },
        defineProperty()
        {
            throw new TypeError('StateManager state is readonly. Use a mutation to change state.');
        },
    });

    cache.set(value, readonlyView);
    return readonlyView;
}

// actions is a map <string, function(state:any, payload:any, actionKey:string): any>
class StateManager extends EventTarget
{
    #state = {};
    #actions = {};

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

        this.status = 'processing';

        try
        {
            let result = this.#actions[actionKey](deepClone(this.#state), payload, actionKey);
            const previousState = this.state;
            this.#state = result;
            this.dispatchEvent(new ActionDispatchEvent(actionKey, payload, previousState, this.state));
        }
        finally
        {
            if (this.status === 'processing')
            {
                this.status = 'resting';
            }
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
}

export { ActionDispatchEvent, StateManager };