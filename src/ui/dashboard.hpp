#pragma once

#include "core/snapshot.hpp"

#include <string>

namespace netlab {

inline constexpr int kDashboardWidth = 90;

// Draws one frame of the dashboard: lines separated by '\n', colours as ANSI escape codes.
// A pure function of the snapshot, so it never touches the live simulation.
std::string renderDashboard(const SimulationSnapshot& snapshot);

}  // namespace netlab
