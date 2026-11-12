# EEGO A4 hardware resources

Only EEGO A4 is built here: ESP32-S3, 16 MB flash and 8 MB PSRAM,
768 x 552 e-ink (52,992 bytes per 1-bit plane), touch and SPI microSD.
See `freeink-sdk/docs/eego-a4-support.md` and `platformio.ini` for actual pins,
optional peripherals and the selected configuration. Other board profiles in
inherited dependency internals are not supported build targets.

Budget internal RAM and PSRAM separately with `HalMemory::getInternalHeap()`
and `getPsramHeap()`, including `largestBlockBytes`. Combined free bytes can
hide internal-heap pressure. `HalMemory::allocatePsram()` returns null rather
than falling back to internal RAM. Preserve that failure contract.

### The Resource Protocol

1. Stack Safety: Limit local function variables to < 256 bytes. The ESP32-C3 default stack is small; use std::unique_ptr or static pools for larger buffers.
2. Heap Fragmentation: Avoid repeated new/delete in loops. Allocate buffers once during onEnter() and reuse them.
3. Flash Persistence: Give large immutable tables static storage and const qualification so the linker can place them in flash. Check the build map for material memory claims; data needed while the flash cache is disabled must be in accessible internal RAM.
4. String Policy: std::string and Arduino String are acceptable in cold file-I/O/setup paths. Hot/render paths use std::string_view for read-only access and snprintf with fixed char[] buffers; an unavoidable std::string must reserve storage first.
5. User-facing strings follow the [translation workflow](generated-files-cache.md#translation-workflow).
6. `constexpr` First: Use `constexpr` for compile-time constants and lookup tables, and `static constexpr` for class-level constants. This enables constant evaluation; it does not guarantee flash placement or remove runtime storage in every use.
7. `std::vector` Pre-allocation: Always call `.reserve(N)` before any `push_back()` loop. Each growth event allocates a new block (2×), copies all elements, then frees the old one — three heap operations that fragment DRAM. When the final size is unknown, estimate conservatively.
8. SD Persistence Throttling: Settings, state, credentials, and other `PersistableStore` JSON files live on SD under `/.crosspoint/` through `HalStorage`; SPIFFS is not mounted. Guard redundant writes and debounce progress saves to avoid serialization, SD I/O, and `storageMutex` cost.
9. Fallible storage follows the [checked-allocation contract](coding-standards.md#heap-buffer-allocation); budget peak coexistence during container growth, not just final size.

---
