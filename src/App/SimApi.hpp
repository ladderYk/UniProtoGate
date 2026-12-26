// src/App/SimApi.hpp - simulation data-plane handler (test fixture only)
// Compiled into UniProtoGate.E2E only; the Lite product does not expose /api/sim.
#ifndef MYPROT_APP_SIMAPI_HPP
#define MYPROT_APP_SIMAPI_HPP

#include <map>
#include <string>
#include <utility>

#include "AppContext.hpp"

namespace MyProt {
namespace Simulation { class SimulationServer; }

namespace App {

/// Device ID -> simulation-server handle (lookup table for the sim extension routes)
typedef std::map<std::string, Simulation::SimulationServer*> SimServerMap;

/// /api/sim/* simulation data plane: status list / registers read (GET) write (POST)
std::pair<int, std::string> HandleSimApi(const HttpRequest& req,
                                         const SimServerMap& sims);

}} // namespace MyProt::App

#endif // MYPROT_APP_SIMAPI_HPP
