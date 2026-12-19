#pragma once

#include <cstddef>
#include <cstdint>

#include "telemetry/composite_telemetry_view.h"
#include "ui/unit_presenter.h"

// CSV lines for data logs: "Time [s]" first, then one column per
// parameter in the units shown on the dash. Unavailable values are empty.
// Each function returns the number of characters written (without the
// terminating NUL), or 0 if the line does not fit into `capacity`.
std::size_t writeLogHeader(char* output, std::size_t capacity,
                           const ParameterId* parameters, std::size_t count,
                           const UnitSettings& units);
std::size_t writeLogRow(char* output, std::size_t capacity, uint32_t elapsed_ms,
                        const ParameterId* parameters, std::size_t count,
                        const CompositeTelemetryView& view, const UnitSettings& units);
// Upper bound of one row, used to keep room in the write buffer.
constexpr std::size_t logRowCapacity(std::size_t count) { return 16U + count * 16U; }
