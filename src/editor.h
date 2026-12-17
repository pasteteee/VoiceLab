#pragma once
#include "analysis.h"
#include <algorithm>
#include <cmath>

// Destructive edits of the track. Times are seconds; every function clamps them to the track.
namespace voice::edit
{
inline size_t Index(const Audio &a, double t)
{
    if (t <= 0)
        return 0;
    return std::min(a.samples.size(), size_t(std::llround(t * a.rate)));
}
inline bool Range(const Audio &a, double begin, double end, size_t &first, size_t &last)
{
    first = Index(a, std::min(begin, end));
    last = Index(a, std::max(begin, end));
    return last > first;
}
// Keep only the selected part.
inline void Crop(Audio &a, double begin, double end)
{
    size_t first, last;
    if (!Range(a, begin, end, first, last))
        return;
    a.samples = std::vector<double>(a.samples.begin() + first, a.samples.begin() + last);
}
// Remove the selected part and join the rest.
inline void Erase(Audio &a, double begin, double end)
{
    size_t first, last;
    if (Range(a, begin, end, first, last))
        a.samples.erase(a.samples.begin() + first, a.samples.begin() + last);
}
inline void Silence(Audio &a, double begin, double end)
{
    size_t first, last;
    if (Range(a, begin, end, first, last))
        std::fill(a.samples.begin() + first, a.samples.begin() + last, 0.0);
}
// Raised-cosine fade: sounds smoother than a linear ramp.
inline void Fade(Audio &a, double begin, double end, bool in)
{
    size_t first, last;
    if (!Range(a, begin, end, first, last))
        return;
    double n = double(last - first);
    for (size_t i = first; i < last; ++i)
    {
        double k = 0.5 - 0.5 * std::cos(3.14159265358979323846 * double(i - first) / n);
        a.samples[i] *= in ? k : 1 - k;
    }
}
// Scales the selected part so that its peak reaches targetDb dBFS. Returns the applied gain.
inline double Normalize(Audio &a, double begin, double end, double targetDb = -1)
{
    size_t first, last;
    if (!Range(a, begin, end, first, last))
        return 1;
    double peak = 0;
    for (size_t i = first; i < last; ++i)
        peak = std::max(peak, std::abs(a.samples[i]));
    if (peak < 1e-9)
        return 1;
    double gain = std::pow(10.0, targetDb / 20) / peak;
    for (size_t i = first; i < last; ++i)
        a.samples[i] = std::clamp(a.samples[i] * gain, -1.0, 1.0);
    return gain;
}
} // namespace voice::edit
