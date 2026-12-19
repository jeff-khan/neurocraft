// HTTP server for the mobile dashboard (served at http://192.168.4.1/).
// Uses the WebServer library bundled with the ESP32 Arduino core (no extra
// dependency). The dashboard polls /api/telemetry; see docs/08-dashboard-and-api.md.
#pragma once

namespace nc {
namespace web {
void begin();
void handle();  // call from loop(); returns quickly when idle
}  // namespace web
}  // namespace nc
