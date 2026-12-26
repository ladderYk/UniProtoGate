// src/App/AppContext.hpp - the sole aggregation point for runtime state + the HTTP request value type
// Purpose: when adding a WebApi extension interface, the handler has a uniform signature (const AppContext&, const HttpRequest&),
//       taking runtime state via ctx - avoiding threading new parameters down the chain layer by layer (the old ApplyRuntimeSync reached 13 params).
// Members are pointers: always non-null in production assembly; E2E local scenarios may trim the construction as needed.
// C++11 aggregate (no default member initializers): use in-place {..} full initialization, order see the member comments.
#ifndef MYPROT_APP_APPCONTEXT_HPP
#define MYPROT_APP_APPCONTEXT_HPP

#include <functional>
#include <string>
#include <vector>
#include "MyProt/Core/Optional.hpp"   // Core::Optional<T> (C++11 compatible, replaces std::optional)

#include <asio.hpp>

#include "MyProt/Core/Config.hpp"
#include "MyProt/Core/Expected.hpp"
#include "MyProt/Core/RuntimeSnapshot.hpp"
#include "MyProt/Gateway/ProtocolGateway.hpp"
#include "MyProt/Polling/PollingEngine.hpp"
#include "MyProt/Polling/LatestValueStore.hpp"
#include "MyProt/Service/ConfigStore.hpp"

namespace MyProt {
namespace App {

/// Callback to apply one config generation to the polling engine - ApplyRuntimeSync calls it after
/// re-assembly completes. Production binds it to PollingEngine::ApplySnapshot (device-level diff:
/// unchanged devices keep their poll groups) rather than Start (whole-generation rebuild).
typedef std::function<void(const std::vector<Core::TagDefinition>&,
                           const std::vector<Core::DeviceConfig>&,
                           const Core::Optional<Core::ResilienceConfig>&)>
    EngineStarter;

/// Optional simulation lifecycle hook - E2E fixture only; the Lite product leaves it empty.
/// ApplyRuntimeSync calls it after the new snapshot is built and before it is published:
/// the implementation stops the previous simulator generation and starts the new one.
/// Returning an error aborts the reload and leaves the old generation untouched.
typedef std::function<Core::VoidExpected(const Core::RuntimeSnapshotPtr&)>
    SimLifecycle;

/// HTTP request value type (input to extension-route handlers; path includes the query string)
struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
};

/// Runtime-state aggregate - shared by production RunProduction and the E2E test isomorphic assembly.
/// Aggregate initialization order: io, gateway, engine, startEngine, snapshot, latest, store, applySim
struct AppContext {
    asio::io_context* io;              // write-path post / engine re-assembly dispatch
    Gateway::ProtocolGateway* gateway;
    Polling::PollingEngine* engine;
    EngineStarter startEngine;         // called by ApplyRuntimeSync after re-assembly (ApplySnapshot semantics)
    Core::RuntimeSnapshotHolder* snapshot;  // current config generation (protocols/devices/tags/server)
    Polling::LatestValueStore* latest;
    Service::ConfigStore* store;       // management-plane read/write service
    SimLifecycle applySim;             // optional test fixture; empty in production
};

}} // namespace MyProt::App

#endif // MYPROT_APP_APPCONTEXT_HPP
