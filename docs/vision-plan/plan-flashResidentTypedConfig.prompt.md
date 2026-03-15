Replace JSON-based ConfigurationManager persistence for the currently active config domains with a flash-native, typed storage layer built around directly readable structs, versioned headers, and copy-on-write bank switching. The recommended approach is to make the persistence gateway own flash pages and typed record access, remove JSON responsibilities from that gateway entirely, keep JSON only as an adapter concern if needed later, and cut scope initially to device plus rendering-owned config because those are the only live ConfigurationManager read/write consumers today.

**Steps**
1. Define the new persistence boundary and naming before code changes. Replace the current meaning of ConfigurationManager with a typed flash-backed store owner, or introduce a new typed store and make ConfigurationManager a thin compatibility alias during the transition. The important rule is that the persistence gateway no longer exposes JsonObject APIs or depends on ArduinoJson. This step blocks all later work.
2. Specify the flash layout for the initial cutover domains: device, outputs, segments, and render-state. Use a fixed top-level store header with magic, schema version, layout version, active bank selector, payload length, CRC, and monotonically increasing commit generation. Store each domain as a typed record inside the active bank so callers can obtain stable typed views after validation. This step blocks the codec and boot work.
3. Choose the in-flash data representation policy for variable-length fields. For the pointer-stable flash-view model to be defensible, replace runtime-owned std::string/std::vector-heavy persistence structs with flash-layout structs that use offsets, counts, fixed-capacity arrays, or a compact string table/arena inside the bank payload. Do not persist raw host ABI layouts of std::string, std::vector, std::optional, or std::variant. Define separate flash-layout types where necessary rather than forcing the existing DTOs to be memory-mapped as-is. This step blocks reliable direct flash access.
4. Split runtime DTOs from flash-layout structs. Keep the existing config DTOs as transport and in-memory mutation types unless they can be made trivially representable without destabilizing the rest of the codebase. Add explicit conversion seams between flash layouts and runtime DTOs for mutation paths, command handlers, and tests. The direct flash access should be for validated read-only views of the persisted bank, not for mutating the current DTO definitions in place.
5. Implement banked copy-on-write commit semantics. Writes should stage a complete new bank image, compute header metadata and CRC, program the inactive bank fully, verify it, and only then flip the active-bank pointer or generation marker. Reads should always resolve exactly one validated active bank and reject torn or corrupt candidates. This step depends on 2 and 3.
6. Add synchronization around config access. Use the existing FreeRTOS mutex utilities so Core 0 remains the single writer and readers never observe partially committed state. Reads should validate the active bank header once per snapshot acquisition; writes should hold the mutation/commit lock for the entire staging and bank-flip window. This step depends on 1 and 5.
7. Rework the boot flow around typed flash state. App startup should read DeviceConfig from the validated active bank rather than from /config/device.json. RenderingManager::begin() should load outputs, segments, and render-state from the typed store, normalize them as needed, and persist any normalization by committing a fresh bank image. This step depends on 4 through 6.
8. Rework update paths to use snapshot-plus-commit semantics. Replace current read<T>()/mutate/write<T>() assumptions with an explicit pattern: acquire current typed snapshot or flash view, materialize a mutable candidate DTO, validate and normalize, stage a full replacement bank, commit it, then publish render commands. RenderingManager already has a good control-side commit boundary; keep the rule that persistence completes before render-command enqueue. This step depends on 5 through 7.
9. Decouple transport JSON from persistence types. Remove ArduinoJson requirements and IsJsonSerializable coupling from the persistence gateway and from config DTOs where practical. For rendering control contracts, keep JSON codecs as adapter-only code that translates command/read-model DTOs to and from transport payloads without implying JSON-backed persistence. This step can run in parallel with 7 and 8 once the flash-layout conversions are defined.
10. Eliminate legacy JSON file assumptions for the targeted domains. Remove /config/device.json, /config/outputs.json, /config/segments.json, and /config/render-state.json from the boot/update path, update docs that currently describe module JSON files as the source of truth, and make any remaining filesystem config behavior explicitly out of scope or follow-on work. This step depends on 7 through 9.
11. Redesign tests around typed-bank persistence. Replace JSON round-trip assertions with bank validation, direct typed-read assertions, corrupt-bank fallback checks, generation increment checks, and copy-on-write atomicity checks. Keep native tests as the main fast feedback loop, but add device-side verification for actual flash programming and boot recovery because native FS shims do not exercise raw flash/XIP semantics. This step depends on 5 through 10.
12. Update architecture docs to reflect the new source of truth. The app-state ownership, configuration-system, and rendering boundary docs need to state that the persistence owner is a flash-backed typed store with Core 0 write ownership and banked commit semantics, not filesystem JSON serialization. This step can happen alongside implementation but must land before considering the migration complete.

**Relevant files**
- c:\ode\pled\src\kernel\ConfigurationManager.h — current persistence gateway interface; remove JsonObject and IsJsonSerializable-driven storage responsibilities.
- c:\ode\pled\src\kernel\ConfigurationManager.cpp — current FS/JSON implementation; replace with bank discovery, validation, typed read access, commit staging, and locking.
- c:\ode\pled\src\App.cpp — device config boot path currently reads and rewrites typed JSON-backed config.
- c:\ode\pled\src\kernel\RenderingManager.h — current render-config ownership and persistence seam; preserve the commit-before-publish pattern.
- c:\ode\pled\src\kernel\RenderingManager.cpp — current outputs/segments/render-state load, normalization, and persist flow; adapt to snapshot-plus-commit typed storage.
- c:\ode\pled\src\config\DeviceConfig.h — currently JSON-coupled DTO; likely becomes pure runtime DTO or gains conversion to a flash-layout record.
- c:\ode\pled\src\config\OutputsConfig.h — currently JSON-coupled and std::string/std::optional/std::variant-heavy; needs a separate flash representation or a strong simplification before direct flash viewing is safe.
- c:\ode\pled\src\config\SegmentConfig.h — currently vector/string-based; same flash-layout split issue as outputs.
- c:\ode\pled\src\config\RenderStateConfig.h — currently the most serialization-entangled and dynamic config type; needs explicit flash-layout design for strings, stages, and parameter values.
- c:\ode\pled\src\control\contracts\rendering\RenderingControlContracts.h — transport DTO surface that should remain persistence-agnostic.
- c:\ode\pled\src\control\contracts\rendering\RenderingControlJsonCodecs.h — adapter-only JSON translation that must stop implying persistence serialization.
- c:\ode\pled\src\control\services\RenderingControlService.cpp — read models and command handlers that should continue operating on runtime DTOs after the persistence swap.
- c:\ode\pled\src\util\FreeRTOS.h — available mutex primitives for serializing store access.
- c:\ode\pled\docs\usage\app-state-ownership.md — authoritative ownership boundary doc that must be updated to describe flash-backed typed persistence.
- c:\ode\pled\docs\vision-plan\04-configuration-system.md — currently documents per-module JSON files and must be rewritten.
- c:\ode\pled\docs\usage\render-runtime-rewrite-boundary.md — preserve the rule that persisted control-side commits happen before render-command publication.
- c:\ode\pled\test\test_a2_configuration_manager_defaults\test_main.cpp — useful baseline for default/fallback semantics after the storage rewrite.
- c:\ode\pled\test\test_a2_configuration_manager_roundtrip\test_main.cpp — should be replaced with typed-bank round-trip and corruption tests.
- c:\ode\pled\test\test_a3_output_manager\test_main.cpp — integration coverage for rendering-owned persistence and normalization behavior.
- c:\ode\pled\test\support\include\HostFsFixture.h — current native storage fixture; likely insufficient once raw-flash semantics replace filesystem-backed config.

**Verification**
1. Add unit tests for flash bank discovery: valid active bank, both banks valid with generation tie-break, inactive-bank fallback, CRC failure, truncated header, and missing magic.
2. Add commit tests for copy-on-write behavior: active bank remains unchanged until full inactive-bank program and verify completes; generation increments exactly once per successful commit.
3. Add typed read tests for DeviceConfig, OutputsConfig, SegmentConfig, and RenderStateConfig covering empty/default state, maximum-sized records, and mixed optional fields.
4. Add render-state normalization tests proving RenderingManager still normalizes persisted render state against segment definitions before publishing commands.
5. Add integration tests for replaceOutputsConfig, replaceSegmentConfig, and replaceRenderStateConfig proving persistence succeeds before render commands are enqueued.
6. Add negative tests for invalid staged payloads, oversize bank payloads, unsupported layout versions, and corrupted inactive banks after a failed write.
7. Run native PlatformIO tests for the affected suites, with per-suite fallback if the aggregate Windows runner locks the native binary.
8. Add at least one device-side smoke test on pico2w to verify real flash programming, reboot persistence, and active-bank recovery after intentionally interrupted writes if the harness can simulate it.
9. Update docs and ensure the documented ownership model matches the implemented commit and cross-core behavior.

**Decisions**
- Included scope: device config plus rendering-owned config domains only for the first cutover.
- Included architectural goal: ConfigurationManager stops being a JSON serialization boundary and becomes a typed flash persistence owner.
- Included storage model: pointer-stable flash-resident bank views with copy-on-write replacement and atomic active-bank switching.
- Excluded from this plan: on-device migration from existing /config/*.json data.
- Excluded from this plan: repo-wide conversion of hypothetical future or dormant JSON-backed module configs beyond the currently active device/rendering domains.
- Recommended constraint: do not memory-map the existing std::string/std::vector/std::variant DTOs directly. Introduce explicit flash-layout structs and conversion seams instead.
- Recommended constraint: keep JSON, if it survives anywhere, only in transport adapters and tests that intentionally exercise transport behavior.

**Further Considerations**
1. The largest technical risk is the current config DTO shape, not the bank-flip mechanism. Direct flash views are only safe if persisted types have explicit ABI-independent layout.
2. If minimizing RAM churn is more important than minimizing implementation complexity, prioritize read-only flash views plus mutable staging buffers; if minimizing engineering risk is more important, accept DTO materialization on read and reserve direct flash views for lower-level records only.
3. If future config domains need the same treatment, factor the bank/header/CRC logic into a reusable typed store core early rather than letting RenderingManager-specific code own the storage policy.