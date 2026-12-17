#pragma once
#include "analysis.h"

namespace voice
{
// Full acoustic analysis. Live mode omits expensive aggregate measurements.
// On failure no results from another engine are retained.
void ApplyPraat(const Audio &, Result &, const std::atomic_bool *cancel = nullptr, bool live = false);
}
