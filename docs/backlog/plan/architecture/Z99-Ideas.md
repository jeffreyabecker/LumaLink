lets consider adding a PIO build script for managing how to include modules and generating the `src\module\ModuleRegistry.h` file.

=================
msgbus transport metadata follow-ons after the generic binding-list refactor:
- define a stable vocabulary document for `transportId`, `bindingKind`, `sourceKind`, and `successSemantic` so adapters do not drift into ad-hoc string spellings.
- split HTTP-specific helper builders into a separate metadata-support header if `ControlCatalogMessages.h` starts collecting too many transport convenience helpers.
- consider replacing free-form `successSemantic` strings with a small typed descriptor if multiple transports need richer success or reply semantics than a single code.
- add explicit schema support for binding parameters and transport-specific extension fields once the first non-HTTP adapter (`ddp.control`, direct TCP, shared serial bus) has a real caller.
- consider a future `transport metadata registry` or policy layer if module health/discovery and msgbus exposure need to share transport capability descriptors.

=============

Make sure that modules are actually inlcuded / excludied from compilation / linking not just ignored during registration.

============

Bluetooth Serial as a control adapter module.

===============
DDP output
automated discovery and adoption of other PLED instances on the local network into 'pheripheral mode'


=================
1d blur overlay?
normalize the exposed identifers between palettes, effects, and overlays

================
update the waveform generator for LFO style nesting

==================
lets add an architecture document formalize an abstract multi-component effect defintiion so that clients can expose logical effects and the users dont have to spend endless hours fucking with things. The goal is to create a specification format so that a client can present something like the Temporal Rainbow Breath Cycle to the user with appropriate abstract seettings while keeping the back-end agnostic of the specific math 
======================
2d-segment / output mapping
======================
mirror segment/output mapping -- so we can mirror segments runs to multiple outputs