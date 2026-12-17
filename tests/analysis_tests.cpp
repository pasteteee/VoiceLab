#include "../src/analysis.h"
#include "../src/insights.h"
#include "../src/editor.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <cstring>
#include <limits>
std::vector<uint8_t> WaveFixture(int format, int bits, bool extended = false, int channels = 1,
                                 int rate = 48000, int validBits = 0)
{
    std::vector<uint8_t> b;
    auto number = [&](uint64_t v, int bytes) {
        for (int i = 0; i < bytes; ++i)
            b.push_back(uint8_t(v >> (i * 8)));
    };
    auto text = [&](const char *s) {
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(s[i]));
    };
    text("RIFF");
    number(0, 4);
    text("WAVE");
    // An odd-length metadata chunk must be skipped with its padding byte.
    text("JUNK");
    number(3, 4);
    number(0, 4);
    text("fmt ");
    number(extended ? 40 : 16, 4);
    number(extended ? 0xfffe : format, 2);
    number(channels, 2);
    number(rate, 4);
    number(rate * channels * bits / 8, 4);
    number(channels * bits / 8, 2);
    number(bits, 2);
    if (extended)
    {
        number(22, 2);
        number(validBits ? validBits : bits, 2);
        number(channels == 2 ? 3 : 0, 4);
        number(format, 4);
        number(0, 2);
        number(0x10, 2);
        for (int v : {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71})
            b.push_back(uint8_t(v));
    }
    text("data");
    number(5 * channels * bits / 8, 4);
    for (double value : {-1.0, -0.5, 0.0, 0.5, 0.99})
        for (int channel = 0; channel < channels; ++channel)
        {
            double sample = value * (channel % 2 ? 0.5 : 1.0);
            if (format == 3)
            {
                uint64_t raw = 0;
                if (bits == 32)
                {
                    float f = float(sample);
                    std::memcpy(&raw, &f, 4);
                }
                else
                    std::memcpy(&raw, &sample, 8);
                number(raw, bits / 8);
            }
            else if (bits == 8)
                number(uint8_t(128 + int(sample * 128)), 1);
            else
            {
                int valid = validBits ? validBits : bits;
                int64_t raw = int64_t(sample * std::ldexp(1.0, valid - 1));
                raw *= int64_t(1) << (bits - valid);
                number(uint64_t(raw), bits / 8);
            }
        }
    if (b.size() % 2)
        b.push_back(0);
    uint32_t length = uint32_t(b.size() - 8);
    for (int i = 0; i < 4; ++i)
        b[4 + i] = uint8_t(length >> (8 * i));
    return b;
}
void WriteFixture(const std::filesystem::path &p, const std::vector<uint8_t> &bytes)
{
    std::ofstream file(p, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
}
int checks = 0;
void Check(bool ok, const char *s)
{
    ++checks;
    if (!ok)
        throw std::runtime_error(s);
    std::cout << "PASS " << s << '\n';
}
voice::Audio Tone(double hz, double seconds = 2, int rate = 16000)
{
    voice::Audio a;
    a.rate = rate;
    a.samples.resize(size_t(seconds * rate));
    for (size_t i = 0; i < a.samples.size(); ++i)
        a.samples[i] = 0.6 * std::sin(6.283185307179586 * hz * i / rate);
    return a;
}
int main()
{
    try
    {
        for (double hz : {65., 100., 220., 440.})
        {
            auto a = Tone(hz);
            auto r = voice::Analyze(a, 0, 2);
            std::cout << hz << " mean=" << r.mean << " jitter=" << r.jitter << " shimmer=" << r.shimmer
                      << " pairs=" << r.pairs << " gne=" << r.gne << '\n';
            Check(std::abs(r.mean - hz) < 1, "known tone F0");
            Check(r.voiced > 95, "tone is voiced");
            Check(r.jitter >= 0 && r.jitter < 0.3, "stable tone jitter");
            Check(r.shimmer >= 0 && r.shimmer < 0.3, "stable tone shimmer");
        }
        auto silence = Tone(0);
        auto sr = voice::Analyze(silence, 0, 2);
        Check(sr.mean == 0 && sr.jitter < 0 && sr.gne < 0, "silence has unavailable metrics");
        std::mt19937 rng(1729);
        std::normal_distribution<double> random(0, 0.1);
        auto noise = silence;
        for (auto &v : noise.samples)
            v = random(rng);
        auto nr = voice::Analyze(noise, 0, 2);
        Check(nr.voiced < 10, "noise is rejected as pitch");
        auto variable = Tone(220, 3);
        double phase = 0;
        for (size_t i = 0; i < variable.samples.size(); ++i)
        {
            double t = double(i) / variable.rate;
            phase += 6.283185307179586 * (180 + 40 * t) / variable.rate;
            variable.samples[i] = 0.6 * std::sin(phase);
        }
        auto vr = voice::Analyze(variable, 0, 3);
        Check(vr.maximum - vr.minimum > 100 && vr.deviation > 25, "frequency sweep statistics");
        auto section = voice::Analyze(variable, 1, 2);
        Check(section.minimum > 215 && section.maximum < 265, "selection bounds");
        auto mod = Tone(200, 3);
        phase = 0;
        for (size_t i = 0; i < mod.samples.size(); ++i)
        {
            double t = double(i) / mod.rate;
            phase += 6.283185307179586 * (200 + 3 * std::sin(6.283185307179586 * 11 * t)) / mod.rate;
            mod.samples[i] = (0.6 + 0.06 * std::sin(6.283185307179586 * 13 * t)) * std::sin(phase);
        }
        auto mr = voice::Analyze(mod, 0, 3);
        Check(mr.jitter > 0.1 && mr.shimmer > 0.5, "period and amplitude variation detected");
        for (int rate : {8000, 44100, 96000})
        {
            auto a = Tone(180, 0.5, rate);
            auto r = voice::Analyze(a, 0, 0.5);
            Check(std::abs(r.mean - 180) < 1, "sample-rate conversion");
        }
        auto path = std::filesystem::temp_directory_path() / L"VoiceLab_roundtrip_тест.wav";
        auto a = Tone(220, 0.5);
        voice::SaveWave(a, path.wstring());
        auto b = voice::LoadWave(path.wstring());
        Check(b.rate == a.rate && b.samples.size() == a.samples.size(), "WAV round trip metadata");
        Check(std::abs(b.samples[17] - a.samples[17]) < 0.00004, "WAV round trip samples");
        std::filesystem::remove(path);
        auto bad = std::filesystem::temp_directory_path() / L"VoiceLab_invalid.wav";
        {
            std::ofstream f(bad, std::ios::binary);
            f << "not wave";
        }
        bool rejected = false;
        try
        {
            voice::LoadWave(bad.wstring());
        }
        catch (...)
        {
            rejected = true;
        }
        std::filesystem::remove(bad);
        Check(rejected, "malformed WAV rejected");
        auto fixturePath = std::filesystem::temp_directory_path() / L"VoiceLab_format_тест.wav";
        for (int bits : {8, 16, 24, 32})
            for (bool extended : {false, true})
            {
                WriteFixture(fixturePath, WaveFixture(1, bits, extended, 2));
                auto decoded = voice::LoadWave(fixturePath.wstring());
                Check(decoded.rate == 48000 && decoded.samples.size() == 5, "PCM format and metadata chunks");
                double expected[] = {-0.75, -0.375, 0, 0.375, 0.7425};
                double tolerance = 2.0 / std::ldexp(1.0, bits - 1);
                for (size_t i = 0; i < 5; ++i)
                    Check(std::abs(decoded.samples[i] - expected[i]) < tolerance,
                          "PCM signed decoding and stereo averaging");
            }
        for (int bits : {32, 64})
            for (bool extended : {false, true})
            {
                WriteFixture(fixturePath, WaveFixture(3, bits, extended, 1, 192000));
                auto decoded = voice::LoadWave(fixturePath.wstring());
                Check(decoded.rate == 192000 && decoded.samples.size() == 5,
                      "Float WAV and extensible Float at 192 kHz");
                Check(std::abs(decoded.samples[4] - 0.99) < 1e-6 && decoded.samples[0] == -1,
                      "Float values decoded");
            }
        WriteFixture(fixturePath, WaveFixture(1, 32, true, 1, 48000, 24));
        Check(std::abs(voice::LoadWave(fixturePath.wstring()).samples[3] - 0.5) < 1e-7,
              "extensible 24 valid bits in 32 bit container");
        WriteFixture(fixturePath, WaveFixture(1, 24, true, 8));
        Check(std::abs(voice::LoadWave(fixturePath.wstring()).samples[3] - 0.375) < 1e-6,
              "eight channel downmix");
        auto floatBytes = WaveFixture(3, 32);
        float nan = std::numeric_limits<float>::quiet_NaN();
        std::memcpy(floatBytes.data() + floatBytes.size() - 4, &nan, 4);
        WriteFixture(fixturePath, floatBytes);
        bool badFloat = false;
        try
        {
            voice::LoadWave(fixturePath.wstring());
        }
        catch (const std::exception &)
        {
            badFloat = true;
        }
        Check(badFloat, "nonfinite Float WAV rejected");
        auto badGuid = WaveFixture(1, 24, true);
        badGuid[56] = 2; // fmt starts at 32, SubFormat GUID at 56.
        WriteFixture(fixturePath, badGuid);
        bool badSubtype = false;
        try
        {
            voice::LoadWave(fixturePath.wstring());
        }
        catch (const std::exception &)
        {
            badSubtype = true;
        }
        Check(badSubtype, "unsupported extensible subformat rejected");
        std::filesystem::remove(fixturePath);
        std::atomic_bool cancel = true;
        Check(voice::Analyze(a, 0, 0.5, &cancel).frames.empty(), "analysis cancellation");
        Check(voice::Analyze(a, 0, 0.01).mean == 0, "short selection");
        auto steady = voice::Analyze(Tone(440), 0, 2);
        auto insight = voice::Explain(steady);
        Check(insight.usable && insight.spreadCents < 2, "steady vowel exercise accepted");
        Check(insight.note.find(L"Ля4") != std::wstring::npos, "nearest musical note A4");
        Check(std::abs(steady.rmsDb - (-7.447)) < 0.1, "recording RMS level dBFS");
        Check(!voice::Explain(sr).usable, "silence cannot receive positive advice");
        Check(!voice::Explain(nr).usable, "noise cannot receive exercise advice");
        auto overload = steady;
        overload.clipped = 1;
        Check(voice::Explain(overload).usable && voice::Explain(overload).preliminary &&
                  voice::Explain(overload).quality == L"Есть перегрузка",
              "clipping flags results without blocking them");
        auto quiet = steady;
        quiet.rmsDb = -55;
        Check(voice::Explain(quiet).usable, "quiet recording retains assessment");
        auto shortResult = steady;
        shortResult.end = shortResult.begin + 0.5;
        Check(voice::Explain(shortResult).usable, "short recording retains comparison");
        auto shortTone = voice::Analyze(Tone(220, 0.5), 0, 0.5);
        auto shortInsight = voice::Explain(shortTone);
        Check(shortInsight.toneAvailable && shortInsight.usable && shortInsight.spreadCents >= 0 &&
                  !shortInsight.note.empty(),
              "half-second tone receives preliminary assessment and musical note");
        Check(shortInsight.advice.find(L"0.50") != std::wstring::npos,
              "short selection warning includes actual duration");
        auto minimalTone = voice::Analyze(Tone(220, 0.12), 0, 0.12);
        Check(voice::Explain(minimalTone).toneAvailable, "minimum supported selection receives assessment");
        Check(!voice::Explain(sr).toneAvailable && !voice::Explain(nr).toneAvailable,
              "silence and noise do not receive invented pitch assessments");
        auto fragmented = steady;
        fragmented.voiced = 50;
        Check(voice::Explain(fragmented).toneAvailable && voice::Explain(fragmented).usable,
              "partial voiced recording can be compared");
        Check(voice::Explain(voice::Analyze(Tone(220, 1), 0, 1)).usable,
              "one-second boundary permits reference comparison");
        Check(voice::Compare(steady, steady).find(L"почти не изменилась") != std::wstring::npos,
              "equal attempts are not called improvement");
        Check(voice::Compare(vr, steady).find(L"меняется сильнее") != std::wstring::npos,
              "frequency sweep comparison detects less steady tone");
        Check(voice::Compare(steady, vr).find(L"Тон ровнее") != std::wstring::npos,
              "steady attempt comparison detects steadier tone");
        for (double hz : {45., 55., 600., 900.})
        {
            auto r = voice::Analyze(Tone(hz, 0.5), 0, 0.5);
            std::cout << "extended " << hz << " -> " << r.mean << "\n";
            Check(std::abs(r.mean - hz) < hz * 0.02, "expanded pitch range");
        }
        auto faint = Tone(180, 0.5);
        for (auto &v : faint.samples)
            v *= 0.00001;
        auto faintResult = voice::Analyze(faint, 0, 0.5);
        Check(std::abs(faintResult.mean - 180) < 1 && faintResult.jitter >= 0 && faintResult.shimmer >= 0 &&
                  faintResult.gne >= 0,
              "very quiet tone yields all metrics");
        auto brief = voice::Analyze(Tone(220, 0.04), 0, 0.04);
        Check(brief.mean > 0 && voice::Explain(brief).toneAvailable && brief.gne >= 0,
              "40 ms selection analysed without eligibility gate");
        auto contaminated = Tone(180, 1);
        std::normal_distribution<double> hiss(0, 0.4);
        for (auto &v : contaminated.samples)
            v += hiss(rng);
        auto noisyTone = voice::Analyze(contaminated, 0, 1);
        std::cout << "noisy tone " << noisyTone.mean << " fallback " << noisyTone.fallbackFrames << "\n";
        Check(std::abs(noisyTone.mean - 180) < 10 && noisyTone.fallbackFrames > 0,
              "noisy tone recovered by fallback search");
        Check(nr.gne >= 0, "GNE available on noise without pitch");
        auto shortLow = voice::Analyze(Tone(100, 0.04), 0, 0.04);
        Check(shortLow.mean > 0 && shortLow.jitter >= 0 && shortLow.shimmer >= 0 && shortLow.gne >= 0,
              "cycle extraction includes edges of a single short frame");
        auto clearVoice = voice::Analyze(Tone(180, 1), 0, 1);
        Check(clearVoice.hasHnr && clearVoice.hnrDb > 30 && std::isfinite(clearVoice.hnrDb),
              "periodic tone has high finite HNR");
        Check(!sr.hasHnr && !nr.hasHnr, "HNR is not invented for silence or unpitched noise");
        Check(brief.hasHnr && std::isfinite(brief.hnrDb), "HNR available on short pitched segment");
        std::mt19937 hnrRandom(12345);
        std::normal_distribution<double> standardNoise(0, 1);
        std::vector<double> sameNoise(16000);
        for (auto &v : sameNoise)
            v = standardNoise(hnrRandom);
        double previousHnr = clearVoice.hnrDb;
        for (double amplitude : {0.03, 0.10, 0.25})
        {
            auto noisy = Tone(180, 1);
            for (size_t i = 0; i < noisy.samples.size(); ++i)
                noisy.samples[i] += amplitude * sameNoise[i];
            auto measured = voice::Analyze(noisy, 0, 1);
            std::cout << "HNR noise=" << amplitude << " -> " << measured.hnrDb << " dB\n";
            Check(measured.hasHnr && measured.hnrDb < previousHnr - 2,
                  "HNR decreases with added noise at fixed voice amplitude");
            previousHnr = measured.hnrDb;
        }
        Check(faintResult.hasHnr && std::abs(faintResult.hnrDb - clearVoice.hnrDb) < 0.5,
              "HNR not changed by lowering amplitude alone");
        // Live pitch, everyday metrics and editing
        {
            auto live = Tone(220, 0.1);
            auto q = voice::QuickPitch(live.samples.data(), 1024, live.rate);
            Check(std::abs(q.hz - 220) < 2 && q.clarity > 0.9, "QuickPitch finds 220 Hz in one window");
            std::vector<double> quiet(1024, 0.0);
            Check(voice::QuickPitch(quiet.data(), quiet.size(), 16000).hz == 0, "QuickPitch silent window");
            auto tone = Tone(220, 2);
            auto r = voice::Analyze(tone, 0, 2);
            auto d = voice::Daily(r);
            Check(d.tone && voice::NoteName(d.noteMidi) == L"Ля3", "Daily names the note");
            Check(d.registerName == L"Меццо-сопрано", "Daily voice register");
            Check(d.clarityScore >= 75, "clean tone scores as clear voice");
            Check(d.inTune > 95, "pure note is in tune");
            Check(d.phonation > 1.5, "phonation of a continuous tone");
            Check(voice::Daily(r, 69).inTune < 5, "A3 is not in tune with target A4");
            voice::Audio silent;
            silent.samples.assign(16000, 0.0);
            Check(!voice::Daily(voice::Analyze(silent, 0, 1)).tone, "silence has no tone");
            voice::Audio e = Tone(100, 2);
            voice::edit::Crop(e, 0.5, 1.5);
            Check(e.samples.size() == 16000, "crop keeps selection");
            voice::edit::Erase(e, 0, 0.25);
            Check(e.samples.size() == 12000, "erase removes selection");
            voice::edit::Silence(e, 0, 0.1);
            Check(e.samples[100] == 0 && e.samples[1500] == 0, "silence zeroes selection");
            voice::edit::Fade(e, 0.25, 0.75, false);
            Check(std::abs(e.samples[11999]) < 0.01, "fade out ends near zero");
            voice::Audio n = Tone(100, 1);
            for (auto &v : n.samples)
                v *= 0.1;
            voice::edit::Normalize(n, 0, 1);
            double peak = 0;
            for (auto v : n.samples)
                peak = std::max(peak, std::abs(v));
            Check(std::abs(peak - std::pow(10.0, -1 / 20.0)) < 1e-6, "normalize to -1 dBFS");
        }        auto demo = Tone(180, 4);
        for (size_t i = 0; i < demo.samples.size(); ++i)
        {
            double t = double(i) / demo.rate;
            demo.samples[i] = 0.38 * std::sin(6.283185307179586 * 180 * t) +
                              0.15 * std::sin(6.283185307179586 * 360 * t) +
                              0.07 * std::sin(6.283185307179586 * 540 * t);
        }
        voice::SaveWave(demo, L"bin/demo_180Hz.wav");
        std::cout << checks << " checks passed\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
