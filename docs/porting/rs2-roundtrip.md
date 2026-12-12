# Sample.rs2 load-save roundtrip harness

- **Issue**: [#24](https://github.com/lollipop-onl/railsim2-portable/issues/24) / [#54](https://github.com/lollipop-onl/railsim2-portable/issues/54) (parent [#10](https://github.com/lollipop-onl/railsim2-portable/issues/10))
- **Binary**: `rs2_roundtrip` (`port/rs2_roundtrip.cpp`), built by the `check` preset
- **ctest**: `rs2_roundtrip` and `rs2_roundtrip_reports_diff`

`rs2_layout_roundtrip()` calls `CSaveFile::Load` + `CSaveFile::Save` with `g_BaseDir` + Layout basenames. The harness links real layout object-graph TUs (see `RS2_ROUNDTRIP_SOURCES` in `CMakeLists.txt`) plus `port/rs2_roundtrip_{stubs,seams,plugins,ptr,readmap,float_lexeme}.cpp`.

## Fixture

`Distribution/en/RailSim2/Layout/Sample.rs2`

Missing fixture → exit **77** (`SKIP_RETURN_CODE`).

`rs2_traingroup_self_test` links `railsim2_native` and reads the five enabled
train groups in the same fixture. It closes each group before the first
`Train` block to avoid loading the train plugins. It checks the enabled flag,
both departure-time words, door state and direction after saving.

## Native saves

The roundtrip harness reuses the IDs that it read from the file. During
gameplay, new objects can appear and existing ones can disappear. Each
`CSaveFile::Save` therefore assigns an eight-digit hexadecimal ID on the
first reference to each object. All writers in that save share the mapping.
Zero denotes a null reference. Taking just the low 32 bits of an address
can make a line and a rail connector share an ID on a 64-bit host.

`rs2_sample_jp` uses the actual simulation to save and reopen `ソラ.rs2`.
It checks that each ID is unique, the steam locomotive's three emitters
have numeric credits, the edited train name survives, and all five trains
move in both sessions. The filename exercises a CP932 character whose
second byte is 0x5c. The filesystem receives the UTF-8 name.

`rs2_missing_station_plugin` runs the roundtrip harness with the station
directory excluded. It checks the missing-plugin report and permits changes
only to the missing station IDs.

## Local

```bash
./scripts/check.sh
# or:
cmake --build --preset check --target rs2_roundtrip rs2_traingroup_test
ctest --preset check --output-on-failure -R 'rs2_roundtrip|rs2_traingroup'
```

## Diff classification (#54, Sample.rs2)

| Category | Status |
|----------|--------|
| Load hang at `TexAnimState` | **Fixed** — real `CTexAnimState::Read`/`Save` in seams (stub returned non-NULL forever) |
| `%p` width / case | **Fixed** — `rs2_ptr32_serial` reverse-maps `g_AddressMap`; `RS2_PTR_FMT "%08X"` under `RS2_ROUNDTRIP` |
| `DepartureTime` / `PDWORD` on LP64 | **Fixed** — the game and harness both read and write the double as two 32-bit hex words, low word first |
| `Enabled` cleared after load | **Fixed** — 64-bit `AsgnPointer` into `double m_DepartureTime` overwrote adjacent `bool`s |
| `SeekList` / `PointList` order | **Fixed** — `vector` instead of `set` under `RS2_ROUNDTRIP` |
| `DiaInst` map iteration order | **Fixed** — `m_DiaOrder` preserves file order |
| `yes`/`no` literals | **Fixed** — `YESNO[]` uses lowercase in roundtrip stubs |
| Plugin `List()` OOM | **Fixed** — `CPluginList::ListIdsOnly()` + `LoadAndGet` stub |
| Float literals (general) | **Fixed** — `rs2_float_remember` + `RS2_F`/`V3Save` replay lexemes; copy lexemes after `push_back` / pier joint locals |
| Rail height-map vectors | **Fixed** — same lexeme path as scalar floats when values are not reallocated |
| Remaining geometry | **Fixed** — `SplitList`/`CPier` lexeme relocation; `ctest rs2_roundtrip` byte-matches Sample.rs2 |

`ctest rs2_roundtrip` exits **0** on Sample.rs2 (493661 bytes in/out).

## Linked game TUs (roundtrip only)

`CSaveFile`, `Script`, object graph (`CRailWay`, `CTrainGroup`, `CScene`, …), `CPlugin` (with `RS2_ROUNDTRIP` stubs). Plugin type bodies live in `port/rs2_roundtrip_plugins.cpp`. `CPlugin.cpp` is **not** on the `railsim2_native` allowlist (tree UI headers fail the compile firewall).

## `RS2_ROUNDTRIP` Save guards (`CSaveFile.cpp`)

- Skip post-load simulation (`Enter`, `RestoreSet`, `Simulate`)
- Preserve loaded `m_Version`, `m_FileDate`
- Omit empty `RailBlockList`; conditional `Simulation{}` / `Window{}` blocks
- Radio state via `GetCheck()` loops instead of `GetNumber()` on zeroed stub widgets
