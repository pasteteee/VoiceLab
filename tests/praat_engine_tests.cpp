// Engine checks on known signals through the full C++ -> Praat.exe -> protocol path.
// (Formerly tests/test_praat_engine.py; direct Praat reference values are in praat_reference_tests.praat.)
#include "../src/praat.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

namespace
{
const double kPi = 3.141592653589793;
int failures = 0, passed = 0;

void Check(bool condition, const std::string &message)
{
    if (!condition) throw std::runtime_error(message);
}
void Test(const char *name, const std::function<void()> &body)
{
    try
    {
        body();
        ++passed;
        std::cout << "ok    " << name << '\n';
    }
    catch (const std::exception &error)
    {
        ++failures;
        std::cout << "FAIL  " << name << ": " << error.what() << '\n';
    }
}
voice::Audio Tone(double hz = 180, double seconds = 1, int rate = 16000, double amplitude = .5)
{
    voice::Audio audio;
    audio.rate = rate;
    const size_t count = size_t(std::llround(seconds * rate));
    for (size_t i = 0; i < count; ++i)
        audio.samples.push_back(amplitude * std::sin(2 * kPi * hz * double(i) / rate));
    return audio;
}
voice::Result Measure(const voice::Audio &audio, bool live = false)
{
    voice::Result result;
    result.end = double(audio.samples.size()) / audio.rate;
    voice::ApplyPraat(audio, result, nullptr, live);
    Check(result.praatAvailable, "Praat must run successfully (run setup_praat.cmd first)");
    return result;
}
bool Missing(const voice::Result &result, const char *key)
{
    const auto *metric = result.Metric(key);
    return metric && !metric->available;
}
bool Warned(const voice::Result &result, const char *key)
{
    return std::find(result.unavailableAnalyses.begin(), result.unavailableAnalyses.end(), key) !=
           result.unavailableAnalyses.end();
}
// Frequency of the strongest raster row in one column.
double PeakFrequency(const voice::Spectrogram &spectrum, int column)
{
    int peak = 0;
    for (int row = 1; row < spectrum.rows; ++row)
        if (spectrum.levels[size_t(row) * spectrum.columns + column] >
            spectrum.levels[size_t(peak) * spectrum.columns + column]) peak = row;
    return spectrum.firstFrequency + peak * spectrum.frequencyStep;
}
std::vector<double> Noise(size_t count, double sd)
{
    std::mt19937 generator(4);
    std::normal_distribution<double> normal(0, sd);
    std::vector<double> values(count);
    for (auto &value : values) value = normal(generator);
    return values;
}
}

int main()
{
    Test("native spectral grid and tone", [] {
        const auto result = Measure(Tone(440));
        Check(result.unavailableAnalyses.empty(), "no unavailable analyses");
        Check(result.spectrograms.size() == 2, "two spectrograms");
        for (const auto &spectrum : result.spectrograms)
            for (int column = 0; column < spectrum.columns; ++column)
                Check(std::abs(PeakFrequency(spectrum, column) - 440) <= spectrum.frequencyStep, "peak at 440 Hz");
        Check(result.spectrograms[1].frequencyStep < result.spectrograms[0].frequencyStep,
              "narrow-band raster has finer frequency bins");
    });
    Test("spectral frequency sweep", [] {
        voice::Audio audio;
        for (int i = 0; i < 16000; ++i)
        {
            const double t = i / 16000.0;
            audio.samples.push_back(.5 * std::sin(2 * kPi * (200 * t + 900 * t * t)));
        }
        const auto result = Measure(audio);
        for (const auto &spectrum : result.spectrograms)
            for (int column = 0; column < spectrum.columns; ++column)
            {
                const double t = spectrum.firstTime + column * spectrum.timeStep;
                Check(std::abs(PeakFrequency(spectrum, column) - (200 + 1800 * t)) < 2 * spectrum.frequencyStep,
                      "peak follows the sweep");
            }
    });
    Test("spectral silence, short selection and bounds", [] {
        voice::Audio silence;
        silence.samples.resize(16000);
        const auto quiet = Measure(silence);
        Check(!Warned(quiet, "spectrogram_5ms") && !Warned(quiet, "spectrogram_25ms"), "silence has spectra");
        for (const auto &spectrum : quiet.spectrograms)
            Check(std::all_of(spectrum.levels.begin(), spectrum.levels.end(), [](uint8_t v) { return v == 0; }),
                  "silent raster is empty");
        const auto brief = Measure(Tone(180, .04));
        Check(brief.spectrograms.size() == 1 && brief.spectrograms[0].window == .005, "only the 5 ms window fits");
        Check(Warned(brief, "spectrogram_25ms"), "missing 25 ms raster is reported");
        const auto longest = Measure(Tone(180, 120, 8000));
        for (const auto &spectrum : longest.spectrograms)
        {
            Check(spectrum.columns <= 1600 && spectrum.rows <= 1024, "raster size is bounded");
            Check(spectrum.maximumFrequency <= 4000, "maximum below Nyquist");
            Check(spectrum.firstTime + (spectrum.columns - 1) * spectrum.timeStep < 120, "time axis inside audio");
            Check(spectrum.firstFrequency + (spectrum.rows - 1) * spectrum.frequencyStep < spectrum.maximumFrequency,
                  "frequency axis inside range");
        }
    });
    Test("complete report on a tone", [] {
        const auto result = Measure(Tone());
        Check(result.unavailableAnalyses.empty(), "no warnings");
        Check(result.frames.size() > 80, "contour frames");
        Check(result.metrics.size() == 45, "45 metrics");
        Check(result.praatEngine == "Praat.exe" && result.praatVersion == "6.1.38", "provenance");
    });
    Test("rates and pitch range", [] {
        for (auto [rate, hz] : {std::pair{8000, 65.0}, {16000, 180.0}, {44100, 440.0}, {48000, 900.0}})
            Check(std::abs(Measure(Tone(hz, 1, rate)).Value("f0_mean") - hz) < .5,
                  "f0 at " + std::to_string(rate) + " Hz rate");
    });
    Test("silence and short audio", [] {
        voice::Audio silence;
        silence.samples.resize(16000);
        const auto quiet = Measure(silence);
        for (const char *key : {"f0_mean", "hnr_mean", "jitter_local", "shimmer_local", "cpps", "f1"})
            Check(Missing(quiet, key), std::string(key) + " unavailable for silence");
        Check(quiet.Value("pauses_percent") == 100, "silence is one pause");
        const auto brief = Measure(Tone(180, .04));
        Check(Missing(brief, "f0_mean") && Warned(brief, "pitch"), "too short for Pitch");
        Check(std::abs(brief.Value("rms_dbfs") + 9.03) < .1, "level still measured");
    });
    Test("pauses include end of recording", [] {
        auto audio = Tone();
        const auto tone = audio.samples;
        audio.samples.resize(audio.samples.size() + 8000);
        audio.samples.insert(audio.samples.end(), tone.begin(), tone.end());
        audio.samples.resize(audio.samples.size() + 8000);
        const auto result = Measure(audio);
        Check(result.Value("pause_count") == 2, "two pauses");
        // Praat's 128 ms intensity window smooths the sound/silence boundaries.
        Check(std::abs(result.Value("pauses_percent") - 100.0 / 3) < 5, "pause share");
    });
    Test("noise and negative HNR", [] {
        const auto clean = Measure(Tone());
        const auto noise = Noise(16000, .3);
        auto noisyAudio = Tone();
        for (size_t i = 0; i < noise.size(); ++i) noisyAudio.samples[i] += noise[i];
        voice::Audio noiseAudio;
        noiseAudio.samples = noise;
        const auto noisy = Measure(noisyAudio), pure = Measure(noiseAudio);
        Check(noisy.Value("hnr_mean") < clean.Value("hnr_mean"), "noise lowers HNR");
        Check(pure.hasHnr && pure.Value("hnr_mean") < 0, "pure noise has negative HNR");
        Check(std::any_of(pure.frames.begin(), pure.frames.end(),
                          [](const voice::Frame &f) { return f.hasHnr && f.hnrDb < 0; }), "negative frame HNR");
        Check(noisy.Value("cpps") < clean.Value("cpps"), "noise lowers CPPS");
    });
    Test("level units and clipping", [] {
        const auto loud = Measure(Tone()), quiet = Measure(Tone(180, 1, 16000, .05));
        Check(std::abs(loud.Value("rms_dbfs") + 9.03089987) < 1e-5, "RMS of a 0.5 sine in dBFS");
        Check(std::abs(loud.Value("rms_dbfs") - quiet.Value("rms_dbfs") - 20) < 1e-5, "20 dB in RMS");
        Check(std::abs(loud.Value("intensity_mean") - quiet.Value("intensity_mean") - 20) < 1e-5, "20 dB in intensity");
        Check(std::abs(loud.Value("hnr_mean") - quiet.Value("hnr_mean")) < .02, "HNR independent of level");
        auto clipped = Tone(180, 1, 16000, 2);
        for (auto &v : clipped.samples) v = std::clamp(v, -1.0, 1.0);
        Check(Measure(clipped).Value("clipped_percent") > 50, "clipping detected");
    });
    Test("formants on source-filter vowel", [] {
        std::vector<double> samples(32000);
        for (int k = 0; k < 240; ++k) samples[size_t(k * 16000.0 / 120)] = 1;
        for (auto [hz, bandwidth] : {std::pair{500.0, 60.0}, {1500.0, 90.0}, {2500.0, 120.0}})
        {
            const double radius = std::exp(-kPi * bandwidth / 16000);
            const double coefficient = 2 * radius * std::cos(2 * kPi * hz / 16000);
            std::vector<double> filtered(samples.size());
            for (size_t i = 2; i < samples.size(); ++i)
                filtered[i] = samples[i] + coefficient * filtered[i - 1] - radius * radius * filtered[i - 2];
            samples = filtered;
        }
        double peak = 0;
        for (double v : samples) peak = std::max(peak, std::abs(v));
        voice::Audio audio;
        for (double v : samples) audio.samples.push_back(v * .7 / peak);
        const auto result = Measure(audio);
        Check(std::abs(result.Value("f1") - 500) < 80, "F1");
        Check(std::abs(result.Value("f2") - 1500) < 80, "F2");
    });
    Test("live mode and invalid input", [] {
        const auto live = Measure(Tone(180, .7), true);
        Check(std::abs(live.Value("f0_mean") - 180) < .1, "live pitch");
        Check(!live.Metric("cpps") && live.frames.size() > 50, "live subset");
        voice::Audio invalid;
        invalid.samples.assign(16000, std::numeric_limits<double>::quiet_NaN());
        voice::Result failed;
        failed.end = 1;
        voice::ApplyPraat(invalid, failed);
        Check(!failed.praatAvailable && failed.metrics.empty(), "non-finite input is rejected");
    });
    std::cout << passed << " passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
