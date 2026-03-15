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



===========

we need to expose a service that UI's can use for rich preset storage. Rather than having the presets be managed device-side we could add a structured storage mechanism that a client could query for arbitrary values which it would then use to issue commands to the device to configure state. lets come up with a design for this that works through the CQRS system. lets write a design document for that


============

Bluetooth Serial as a control adapter module.

===============
DDP output
automated discovery and adoption of other PLED instances on the local network into 'pheripheral mode'



1d blur overlay?