#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
namespace voice
{
struct Audio
{
    int rate = 16000;
    std::vector<double> samples;
};
struct Frame
{
    double time = 0, hz = 0, confidence = 0;
    double periodicCorrelation = -1;
    double db = -120; // frame RMS level before normalization, dBFS
    double hnrDb = 0, intensityDb = 0;
    bool hasHnr = false, hasIntensity = false;
    double formants[3] = {};
};
struct AcousticMetric
{
    std::string key;
    double value = 0;
    bool available = false;
};
struct Spectrogram
{
    int columns = 0, rows = 0;
    double window = 0, firstTime = 0, timeStep = 0;
    double firstFrequency = 0, frequencyStep = 0, maximumFrequency = 0;
    // Frequency-major raster: 0..255 represents -60..0 dB relative to its peak.
    std::vector<uint8_t> levels;
};
struct Result
{
    std::vector<Frame> frames;
    double mean = 0, deviation = 0, minimum = 0, maximum = 0;
    double jitter = -1, shimmer = -1, gne = -1, voiced = 0, clipped = 0;
    double rmsDb = -120, confidence = 0;
    double hnrDb = 0;
    bool hasHnr = false;
    bool praatAvailable = false;
    std::wstring praatStatus;
    std::string praatEngine, praatVersion; // from the META record, e.g. "Praat.exe" "6.1.38"
    std::vector<AcousticMetric> metrics;
    std::vector<std::string> unavailableAnalyses;
    std::vector<Spectrogram> spectrograms;
    int fallbackFrames = 0, periodPairs = 0, amplitudePairs = 0;
    int cycles = 0, pairs = 0;
    double begin = 0, end = 0;
    const AcousticMetric *Metric(const std::string &key) const
    {
        for (const auto &metric : metrics)
            if (metric.key == key) return &metric;
        return nullptr;
    }
    double Value(const std::string &key, double missing = -1) const
    {
        const auto *metric = Metric(key);
        return metric && metric->available ? metric->value : missing;
    }
};
// Fast single-window pitch estimate for live display while recording.
struct LivePitch
{
    double hz = 0, clarity = 0, db = -120;
};
LivePitch QuickPitch(const double *x, size_t n, int rate);
Result Analyze(const Audio &, double begin, double end, const std::atomic_bool *cancel = nullptr);
Audio LoadWave(const std::wstring &);
void SaveWave(const Audio &, const std::wstring &);
} // namespace voice
