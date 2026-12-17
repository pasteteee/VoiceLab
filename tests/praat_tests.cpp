#include "../src/praat.h"
#include "../src/insights.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <chrono>
#include <thread>

void Check(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}
voice::Audio Tone(bool modulated = false)
{
    voice::Audio audio;
    for (int i = 0; i < audio.rate * 2; ++i)
    {
        double t = double(i) / audio.rate;
        double amplitude = modulated ? 0.5 + 0.2 * std::sin(2 * 3.141592653589793 * 12 * t) : 0.5;
        audio.samples.push_back(amplitude * std::sin(2 * 3.141592653589793 * 180 * t));
    }
    return audio;
}
voice::Result Measure(const voice::Audio &audio, double begin = 0, double end = 2)
{
    voice::Result result;
    result.begin = begin;
    result.end = end;
    voice::ApplyPraat(audio, result);
    Check(result.praatAvailable, "Praat must run successfully (run setup_praat.cmd first)");
    return result;
}
int main()
{
    try
    {
        const auto steady = Measure(Tone());
        Check(std::abs(steady.mean - 180) < .1 && steady.frames.size() > 100, "Praat pitch contour and mean");
        Check(steady.hasHnr && steady.hnrDb > 40, "native Praat HNR");
        Check(std::abs(steady.rmsDb + 9.03089987) < .001, "Praat RMS in dBFS");
        Check(steady.metrics.size() == 45 && !steady.praatVersion.empty(), "complete extended report and provenance");
        Check(steady.Value("cpps") > 10 && steady.gne > .9, "native CPPS and GNE available");
        Check(steady.Value("pulse_count") > 300, "native voice report pulse count");
        Check(voice::Daily(steady).tone, "Praat results feed product metrics");
        Check(steady.jitter >= 0 && steady.jitter < 0.05, "steady jitter percent");
        Check(steady.spectrograms.size() == 2, "native wide-band and narrow-band spectrograms");
        for (const auto &spectrum : steady.spectrograms)
        {
            Check(spectrum.levels.size() == size_t(spectrum.columns) * spectrum.rows, "raster dimensions survive protocol");
            size_t peak = 0;
            const int column = spectrum.columns / 2;
            for (int row = 1; row < spectrum.rows; ++row)
                if (spectrum.levels[size_t(row) * spectrum.columns + column] >
                    spectrum.levels[peak * spectrum.columns + column]) peak = size_t(row);
            Check(std::abs(spectrum.firstFrequency + peak * spectrum.frequencyStep - 180) <= spectrum.frequencyStep,
                  "spectral raster axis locates known tone");
        }
        Check(steady.shimmer >= 0 && steady.shimmer < 0.05, "steady shimmer percent");
        const auto modulated = Measure(Tone(true));
        Check(modulated.shimmer > 5 && modulated.shimmer < 20, "amplitude modulation in percent");
        auto varying = Tone();
        for (size_t i = 0; i < varying.samples.size(); ++i)
        {
            const double t = double(i) / varying.rate;
            varying.samples[i] = 0.5 * std::sin(2 * 3.141592653589793 * 180 * t +
                                              0.7 * std::sin(2 * 3.141592653589793 * 12 * t));
        }
        const auto frequencyModulated = Measure(varying);
        Check(frequencyModulated.jitter > 0.5 && frequencyModulated.jitter < 5,
              "period modulation in percent");
        auto mixed = Tone(true);
        const auto constant = Tone();
        mixed.samples.insert(mixed.samples.end(), constant.samples.begin(), constant.samples.end());
        const auto selected = Measure(mixed, 2, 4);
        Check(std::abs(selected.shimmer - steady.shimmer) < 1e-9, "only selected audio is measured");
        Check(selected.frames.front().time >= 2 && selected.frames.back().time < 4,
              "selected contour uses absolute track time");
        for (const auto &spectrum : selected.spectrograms)
            Check(spectrum.firstTime >= 2 && spectrum.firstTime + (spectrum.columns - 1) * spectrum.timeStep < 4,
                  "spectral time axis follows selected track segment");
        voice::Audio silence;
        silence.samples.resize(silence.rate * 2);
        const auto silent = Measure(silence);
        Check(silent.jitter == -1 && silent.shimmer == -1, "undefined values remain unavailable");
        Check(!silent.hasHnr && silent.mean == 0 && silent.Value("pauses_percent") == 100,
              "silence has no invented pitch or HNR and is classified as silence");
        voice::Result live;
        live.end = .7;
        voice::ApplyPraat(constant, live, nullptr, true);
        Check(live.praatAvailable && std::abs(live.mean - 180) < .1 && live.hasHnr,
              "live mode uses Praat pitch and HNR");
        Check(!live.Metric("cpps"), "live mode omits expensive full report");
        Check(live.spectrograms.empty(), "live mode skips full spectral rasters");
        voice::Result cancelled;
        cancelled.jitter = cancelled.shimmer = 42;
        std::atomic_bool cancel{true};
        voice::ApplyPraat(constant, cancelled, &cancel);
        Check(!cancelled.praatAvailable && cancelled.jitter == -1 && cancelled.shimmer == -1,
              "cancelled analysis cannot expose fallback values");
        auto invalid = Tone();
        invalid.samples[0] = std::numeric_limits<double>::quiet_NaN();
        voice::Result failed;
        failed.end = 2;
        failed.jitter = failed.shimmer = 42;
        voice::ApplyPraat(invalid, failed);
        Check(!failed.praatAvailable && failed.jitter == -1 && failed.shimmer == -1,
              "backend failure cannot expose fallback values");
        voice::Result interrupted;
        interrupted.end = 2;
        std::atomic_bool abort{false};
        auto started = std::chrono::steady_clock::now();
        std::thread interrupter([&] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); abort = true; });
        voice::ApplyPraat(constant, interrupted, &abort);
        interrupter.join();
        Check(!interrupted.praatAvailable && interrupted.frames.empty(), "running process is cancellable");
        Check(std::chrono::steady_clock::now() - started < std::chrono::seconds(3), "cancellation stays responsive");
        voice::Result brief;
        brief.end = .04;
        voice::ApplyPraat(constant, brief);
        Check(brief.praatAvailable && brief.mean == 0 && brief.jitter < 0 && brief.rmsDb > -20,
              "unsupported short pitch window leaves other Praat measurements available");
        Check(brief.spectrograms.size() == 1 && brief.spectrograms.front().window == .005,
              "short selection keeps broad-band spectrum without fabricating a longer window");
        std::cout << "Praat integration: all checks passed. Jitter=" << steady.jitter
                  << "% Shimmer=" << steady.shimmer << "% Modulated shimmer=" << modulated.shimmer << "%\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
