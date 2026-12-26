# UniProtoGate — Lite Protocol Gateway

[简体中文](README.zh.md) | **English**

UniProtoGate is the **lite edition** of [MyProt](../MyProt-master). It keeps the config-driven multi-protocol, multi-device acquisition core, ships six built-in protocol definitions as **read-only**, and drops northbound MQTT, southbound ingest, the in-process simulator and trial rendering.

The target workflow is deliberately small: **pick a protocol -> configure devices and tags -> watch live data**.

---

## Kept vs. removed

### Kept

| Capability | Notes |
|------------|-------|
| Config-driven protocol engine | Request templates, variable pools and derived expressions; C++11; protocols described in JSON |
| Six built-in protocols | `mitsubishi-mc-3e`, `modbus-tcp`, `omron-fins-tcp`, `s7-1200`, `seer`, `twincat-ads` |
| Multi-device polling | `devices` in `configs/tags.json`; grouped polling and connection pooling |
| Tags and writes | Read/write operations, `readBack`, quality codes and a latest-value cache |
| Live monitoring | WebUI live values, quality and timestamps over SSE |
| Config management | Create/update/delete devices and tags, backups, rollback and hot reload |
| Deep validation | Schema + semantic + trial-render validation blocks bad configs before saving |
| Management security | Token auth, rate limiting, crash diagnostics (management plane is plaintext HTTP; southbound device channels support optional TLS) |
| Observability | Structured logs, `/metrics` (Prometheus), `/health` |

### Removed

| Removed | Why |
|---------|-----|
| Northbound MQTT publishing | The lite edition is a local acquisition console, not an upstream integration node |
| Southbound MQTT / TCP / HTTP pull | The only data source is gateway-initiated polling |
| Protocol simulator (product runtime) | No need to synthesize slaves inside the gateway; E2E still links the `Simulation` library |
| Trial render / response preview API | Protocol authoring tools, removed together with protocol writes |
| MQTT probe panel | Depends on northbound MQTT |
| Protocol create / update / delete / restore | Built-in protocols ship with the release and are read-only at runtime |

> `src/Simulation` remains in the tree but is linked **only by the E2E runner**; it is not part of `UniProtoGate.exe`.

---

## Quick start

### Build

Requires Visual Studio 2015 (v140, C++11) and Windows SDK 8.1+.

```bat
scripts\build.bat Release x64
```

Outputs:

```
build\Release\x64\bin\UniProtoGate.exe
build\Release\x64\bin\tests\MyProt.*.Tests.exe
build\Release\x64\bin\MyProt.E2E.exe
```

> Library and test projects plus the C++ namespace keep the `MyProt` prefix to stay mergeable with upstream. The shipped product is `UniProtoGate.exe`.

### Run

```bat
build\Release\x64\bin\UniProtoGate.exe --config configs --port 8080
```

- No arguments: uses `configs/` in the current directory and binds the management plane to `127.0.0.1:8080`
- `--config <dir>`: config directory (prefer an ASCII-only path, see limitations)
- `--port N`: management port
- `--bind <ipv4>`: management bind address (default `127.0.0.1`, loopback only; remote access requires `0.0.0.0` plus auth)
- `--version` / `--help`: release string and usage

Open `http://127.0.0.1:8080` for the management console.

### Read-only protocol contract

At startup the gateway calls `SetProtocolsReadOnly(true)` and advertises the edition on `/health`:

```json
{"status":"ok","version":"2.1.0-rc.1","authRequired":false,"tls":false,
 "edition":"lite","protocolsReadOnly":true,"variablesOnly":false}
```

| Request | Result |
|---------|--------|
| `GET /api/config/protocols` | 200 |
| `GET /api/config/protocols/<name>` | 200 |
| `PUT /api/config/protocols/<name>` | **403** |
| `DELETE /api/config/protocols/<name>` | **403** |
| `POST /api/config/protocols/<name>/backups/<tag>/restore` | **403** |
| `PUT/DELETE /api/config/tags/<name>` | 200 (devices and tags stay editable) |

The WebUI turns the protocol page into a **read-only JSON viewer** after reading `/health`: create, delete, save and rollback controls are hidden and the editor shows "Read-only - built-in protocols cannot be modified". The server-side 403 is the final guard, so direct API calls cannot bypass the UI either.

---

## Layout

```
UniProtoGate/
├── UniProtoGate.sln          # Windows build entry
├── CMakeLists.txt            # Linux / CI build entry
├── src/
│   ├── Core/                 # Expected<T,E>, config POCOs, logging, metrics
│   ├── Transport/            # IChannel, TCP/TLS/serial, framing
│   ├── Engine/               # request builder, response parser, expressions
│   ├── Service/              # config store, deep validation, directory loading
│   ├── Gateway/              # gateway facade, channel pool, read/write services
│   ├── Polling/              # grouped polling and latest-value cache
│   ├── WebApi/               # REST management plane (with the read-only switch)
│   ├── Simulation/           # simulator library used by E2E only
│   └── App/                  # UniProtoGate entry point + RuntimeGlue
├── configs/
│   ├── protocols/*.json      # six built-in protocols (read-only)
│   └── tags.json             # devices, tags, WebApi and resilience settings
├── webui/                    # Vue 3 + Element Plus console
├── scripts/                  # build, CI, smoke, packaging
├── docs/                     # design docs (upstream full-edition chapters kept for reference)
└── UPSTREAM.md               # upstream sync and drift policy
```

---

## Regression and packaging

```powershell
# Full gate: build + 4 unit suites + E2E + WebUI tests/build + read-only API smoke
powershell -ExecutionPolicy Bypass -File scripts\ci.ps1

# Contract smoke only (requires a built binary)
powershell -ExecutionPolicy Bypass -File scripts\smoke.ps1

# dist\UniProtoGate-<version>-Windows-x64.zip + .sha256
powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1
```

Current baseline: 4 unit suites green, E2E `356 passed, 0 failed`, WebUI `57 passed`, 9 API smoke checks green.

---

## Variables-only mode (field-operator separation)

For deployments where field operators should only maintain acquisition tags, enable it via an environment variable:

```bat
set UNIPROTOGATE_VARIABLES_ONLY=1
build\Release\x64\bin\UniProtoGate.exe --config configs --port 8080
```

When enabled, `/health` reports `"variablesOnly":true` and responsibilities split between engineering and field operation:

| Area | Engineering (default, off) | Variables-only (on) |
|------|----------------------------|---------------------|
| Built-in protocols | Read-only (403) | Read-only (403) |
| `devices` / `resilience` / `webApi` | Editable | **Locked** — PUT/DELETE/restore of the whole `tags.json` return 403 |
| Acquisition `tags` | Edited via `tags.json` | Only via `PUT /api/variables` (replaces the `tags` array) |
| WebUI | Overview / Live / Config (protocols + devices & tags) | Overview / Live / **Acquisition Tags** (point-type presets, add/edit/delete; advanced mode hidden) |

- `GET /api/variables` returns `{devices, tags}` (devices are read-only for selection); `PUT /api/variables` accepts `{"tags":[...]}`, reads the current `tags.json`, **replaces only the `tags` array**, keeps all other fields intact, and reuses `ConfigStore::Save` (validate → backup → atomic write → hot reload, auto-rollback on failure).
- The WebUI "Acquisition Tags" page provides **point-type presets** per device protocol (e.g. Modbus holding register UInt16, S7 DB word, SEER robot status): operators fill device, point type, tag name, address and scan rate, and the preset derives `operation` / `variables` / `finalType` / `coalesce`. Selecting a device or point type shows protocol/point hints plus a live preview of the generated fields.
- In engineering mode, the `operation` / `writeOperation` dropdowns in "Devices & Tags" also show per-operation hints (function code, read/write direction, data type, required address parameters).
- Disabled by default, preserving full engineering editability and existing regression behavior.

## Linux deployment (acquisition program)

Linux uses CMake (C++11, pthread only, optional OpenSSL) and installs a single `UniProtoGate` binary plus `configs/` and `webui/dist/`:

```bash
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release \
      -DMYPROT_BUILD_TESTS=OFF -DMYPROT_WITH_TLS=OFF
cmake --build build-linux -j$(nproc)
cmake --install build-linux --prefix /opt/uniprotogate
```

Run (use an **ASCII-only config path**, see limitations):

```bash
cd /opt/uniprotogate
UNIPROTOGATE_VARIABLES_ONLY=1 ./bin/UniProtoGate --config configs --port 8080
```

Open `http://<host-ip>:8080` for the "Acquisition Tags" page. For remote management access, set `webApi.bindAddress` to `0.0.0.0` in `configs/tags.json`, enable `requireAuth=true` and set `UNIPROTOGATE_API_TOKEN`.

---

## Known limitations

1. **Use an ASCII-only config path.** The current build fails to enumerate `protocols/` under non-ASCII paths (for example a `%TEMP%` containing a localized user name) and exits with code 2. `scripts/smoke.ps1` therefore stages its temporary config under the repository `build/` directory.
2. **Protocols cannot be added.** Use the full MyProt edition for new protocols or protocol authoring tools.
3. **No northbound, southbound or simulator.** The related management APIs and UI panels are not part of the product.
4. **CMake is not verified on this machine.** Only MSBuild (v140) was exercised locally; CMake targets were renamed in sync and still need a real Linux/CI build.

---

## Relationship to upstream

UniProtoGate forks from MyProt commit `2ba7f9b` as an independent repository:

- **Library layer** (Core / Engine / Transport / Gateway / Polling / Service / WebApi) tracks upstream as closely as possible;
- **Product layer** (App / webui / scripts / docs) is allowed to diverge, with differences recorded in ADRs;
- Sync workflow, drift checks and conflict handling live in [UPSTREAM.md](UPSTREAM.md).

Decision record: [docs/adr/0026-lite-edition-scope.md](docs/adr/0026-lite-edition-scope.md).
