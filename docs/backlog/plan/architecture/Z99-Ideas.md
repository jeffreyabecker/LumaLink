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

Bluetooth Serial as a control adapter module.

===============
DDP output
automated discovery and adoption of other PLED instances on the local network into 'pheripheral mode'

1d blur overlay?