lets consider adding a PIO build script for managing how to include modules and generating the `src\module\ModuleRegistry.h` file.

==========
we should radically rework the ConfigManager to help the managers support richer state management. Right now we have several problems:
1) all state is always stored in ram and synced to the filesystem as json
2) multiprocess access which is going to be a problem for the rendering pipeline if it tries to read the configured state during an update
3) there's no batching of writes to disk or other considerations

we should support:
* direct storage of non-serialized types in flash because all our targets support direct read access
* clear locking semantics
* copy-on write for control of the rendering pipeline

============
we should move to a push oriented delta application interface for updating the rendering pipeline rather than having the rendering pipeline calculate its changes.
in such a system the rendering pipeline would expose a queue of changes to be applied at the start of the next cycle. external systems (rendering manager, etc) would
calculate the changes to be applied (add output, remove output, etc) *IN THE REQUIRED ORDER* and queue them up. At the top of the loop, the rendering manager would 
dequeue all required changes and apply them to its internal state before beginning the render.


=================
We should come up with a clear rendering loop lifecycle which is designed to partition the time inside the rendering hot loop so that we're guarenteed to keep th rendering
cadence as configured.


