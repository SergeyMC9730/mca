# AGENTS.md

Guidance for coding agents working in this repository. Read `README.md` and `SBC.md` for user-facing setup and deployment details.

## Project facts

- MCA is primarily C with classic browser JavaScript that has no build step or bundler.
- Executables are built by CMake: `mca-translator`, `mca-web`, `mca-search`, and the optional `mca-index-day` / `mca-index-players` tools.
- Shared archive readers and helpers live in `src/shared/`; IRC parsing is compiled once as the `mcaparser` static library and linked into both translator and web. Do not fork parser logic into another component.
- Archives are directory trees containing `listing.txt`, `actor_registry.bin`, `meta.json`, and `database.json`. Message IDs embed a byte offset into a day's listing. Preserve existing records and ID stability unless a task explicitly changes the format and accounts for migration.
- Registry reference width is machine-dependent. Readers and live writes honor `MCA_REGISTRY_WORD_BYTES` (`4` or `8`). Test both widths where format code changes.
- Build configuration supports cJSON either from `ext/cJSON` or pkg-config `libcjson`. SQLite player indexing can be disabled with `-DMCA_PLAYER_INDEX=OFF`.

## Build and test

Use an out-of-tree build directory. Typical checks:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

If `ext/cJSON` is unavailable locally, system libcjson is used. Optional tools:

- Python integration tests (`tests/*.py`) run with `python3 -I` and expect the target binary directory as their argument; they use temporary directories and loopback ports.
- `tests/frontend_live.js` can run directly with `node`.
- For C memory/threading changes, a Debug build with `-fsanitize=address,undefined -fno-omit-frame-pointer` is useful. Sanitizer settings should be passed as `CMAKE_C_FLAGS` in a separate build directory.
- Run `git diff --check` before finishing. Report what was tested; board-only benchmarks or database checks are not reproducible in unit tests.

## Safety and data integrity

- Never run write-capable tools or tests against a user's production `output/` archive. Use temporary directories or explicitly requested staging copies.
- Tests must not bind the default web port `8888`; choose an ephemeral loopback port and set `MCA_BIND_ADDRESS=127.0.0.1`.
- Treat existing archives as user data. Do not delete, rewrite, or reindex them without explicit scope. In particular, minimizing an old listing or changing record bytes can invalidate message IDs and page sidecars.
- Derived indexes (`*.pages`, `players.sqlite3`) are disposable snapshots. Rebuild or invalidate them when source archive data changes. Live mode invalidates changed day sidecars and removes the snapshot player index at startup.
- Only one writer may modify an archive at a time. Translator full imports must not run concurrently with a live web tailer on the same `output/`.
- Live appends use temporary files, `fsync`, and rename for registry/meta/database updates and in-process reader/writer locking. Preserve that ordering and rollback behavior. Never leave a registry pointing at unwritten listing ranges.
- The source-byte positions in `database.json` (`logfiles`) are part of restart correctness. Update them only after the corresponding listing/registry/meta commit succeeds.
- Keep parser behavior consistent between translator and live tailer. Relative-date formats (IRSSI/ZNC) depend on seeded day state; cover cold-start behavior when touching this code.

## C coding constraints

- Builds target 32-bit ARM as well as 64-bit Linux. `time_t` can be 64-bit while `long` is 32-bit. Format timestamps with `PRIdMAX` / `intmax_t`, and use `%zu` for `size_t` values in diagnostics.
- Use `_FILE_OFFSET_BITS=64`-compatible calls (`fseeko`, `ftello`, `off_t`) for archive and source files. Several source files need `_XOPEN_SOURCE` before includes for `strptime`/`realpath`.
- Check file sizes, counts, and offset/length arithmetic before allocation or reads. Keep row/record limits in the shared readers. Reject malformed registry data instead of returning partial results.
- Do not use raw native structs for persisted offsets where an explicit-width helper is already available. New persisted indexes should use fixed-width little-endian fields; legacy archive registries remain host-width/endian for compatibility.
- Preserve C API ownership conventions: callers free returned buffers, MHD response buffers marked allocated are owned by libmicrohttpd, and registry pointers reference borrowed strings.
- Keep existing API response shapes. For example, `get_logs` and `get_user_logs` return message strings followed by a final array of message IDs, which the browser logic relies on.

## Web and frontend conventions

- Register new read API handlers in `src/web/inc/mcoc/web.h`, dispatch in `src/web/src/api.c`, and acquire archive read locks inside any handler that reads `output/` files. Do not hold the read lock while queueing/sending a response unless necessary.
- Live endpoints read the in-memory recent-message ring, not archive files directly. Publish records to the ring only after the archive append succeeds.
- The website is plain scripts loaded by `web/index.html` and `web/index-ru.html`. User-visible strings need entries in `web/mca-translation.js` for both `en` and `ru`, and markup changes generally need both HTML pages.
- Use `textContent` or existing escaping helpers for chat content and other untrusted input. Do not introduce unsanitized `innerHTML`.
- Live browser updates are opt-in and off by default. Do not add automatic polling before the visitor enables the control. Handle stale in-flight responses with generation checks and deduplicate message IDs.
- Keep the UI usable on narrow/mobile screens and preserve existing theme/search behavior.

## Common pitfalls

- Modifying `src/translator/` alone may leave the live web parser diverged; shared parser changes belong in `mcaparser`.
- A day's `listing.txt` must end in a newline before appending a complete record. Roll back both listing and newly created directories/files on failure paths when applicable.
- `get_record` and live appends can create new date directories; keep directory traversal consistent with archive readers.
- `database.json` updates must preserve unrelated keys (`banned_players`, `logfiles`, and future fields). Atomic read-modify-write with temporary file + rename is the existing pattern.
- Do not commit `build/`, `output/`, editor files, or local secrets. Do not commit or push changes unless the user asks.
