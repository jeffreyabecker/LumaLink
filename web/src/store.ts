export type StoreListener<T> = (state: T) => void;

export function createStore<T>(initialState: T)
{
  let state = initialState;
  const listeners = new Set<StoreListener<T>>();

  function notify()
  {
    for (const listener of listeners)
    {
      listener(state);
    }
  }

  return {
    get()
    {
      return state;
    },
    set(nextState: T)
    {
      state = nextState;
      notify();
    },
    update(updater: (state: T) => T)
    {
      state = updater(state);
      notify();
    },
    subscribe(listener: StoreListener<T>)
    {
      listeners.add(listener);
      return () => {
        listeners.delete(listener);
      };
    }
  };
}