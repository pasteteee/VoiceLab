#define NOMINMAX
#include <windows.h>
#include "praat.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace voice
{
namespace
{
namespace fs = std::filesystem;
struct Handle
{
    HANDLE value = nullptr;
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
struct TempFiles
{
    fs::path reserved, input, output; // reserved: unique name created by GetTempFileNameW
    ~TempFiles()
    {
        std::error_code error;
        fs::remove(reserved, error);
        fs::remove(input, error);
        fs::remove(output, error);
        // Intermediate table written by the script; left behind only if the process was stopped.
        fs::remove(output.wstring() + L".table", error);
    }
};
// Searches the executable folder and up to three parent folders for a project file.
fs::path FindUp(const fs::path &relative)
{
    wchar_t executable[32768];
    DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
        throw std::runtime_error("Executable path unavailable");
    auto folder = fs::path(executable).parent_path();
    for (int i = 0; i < 4 && !folder.empty(); ++i, folder = folder.parent_path())
        if (fs::exists(folder / relative))
            return folder / relative;
    return {};
}
bool Stopped(const std::atomic_bool *cancel) { return cancel && cancel->load(); }

// Mono IEEE float64 WAV: Praat reads it without converting the samples.
void WriteWav(const fs::path &path, const double *samples, size_t count, int rate)
{
    if (count > (UINT32_MAX - 36) / sizeof(double))
        throw std::runtime_error("Audio too long");
    const uint32_t data = uint32_t(count * sizeof(double));
    const uint32_t riff = 36 + data, fmtSize = 16, sampleRate = uint32_t(rate);
    const uint32_t byteRate = sampleRate * uint32_t(sizeof(double));
    const uint16_t format = 3, channels = 1, align = sizeof(double), bits = 64;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    auto put = [&](const void *value, size_t size) { file.write(static_cast<const char *>(value), std::streamsize(size)); };
    put("RIFF", 4); put(&riff, 4); put("WAVE", 4);
    put("fmt ", 4); put(&fmtSize, 4); put(&format, 2); put(&channels, 2);
    put(&sampleRate, 4); put(&byteRate, 4); put(&align, 2); put(&bits, 2);
    put("data", 4); put(&data, 4); put(samples, data);
    if (!file) throw std::runtime_error("Cannot write audio");
}

enum class Run { Completed, Failed, Cancelled, Timeout };

// Starts Praat in console mode and waits for it; cancellation and the time limit stop the process.
Run RunPraat(const fs::path &praat, const fs::path &script, const TempFiles &files, bool live,
             const std::atomic_bool *cancel)
{
    // Every path is a quoted argument passed directly to CreateProcessW, without a shell.
    std::wstring command = L"\"" + praat.wstring() + L"\" --run --no-pref-files --utf8 \"" +
        script.wstring() + L"\" \"" + files.input.wstring() + L"\" \"" + files.output.wstring() +
        L"\" " + (live ? L"live" : L"full");
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(praat.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, script.parent_path().c_str(), &startup, &process))
        throw std::runtime_error("Cannot start Praat");
    Handle processHandle{process.hProcess}, threadHandle{process.hThread};
    const ULONGLONG started = GetTickCount64();
    for (;;)
    {
        DWORD wait = WaitForSingleObject(process.hProcess, 50);
        if (wait == WAIT_OBJECT_0) break;
        if (wait == WAIT_FAILED || Stopped(cancel) || GetTickCount64() - started > 60000)
        {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            return Stopped(cancel) ? Run::Cancelled : Run::Timeout;
        }
    }
    DWORD code = 1;
    if (!GetExitCodeProcess(process.hProcess, &code)) return Run::Failed;
    return code == 0 ? Run::Completed : Run::Failed;
}
}

void ApplyPraat(const Audio &audio, Result &result, const std::atomic_bool *cancel, bool live)
{
    const double begin = result.begin, end = result.end;
    result = Result{};
    result.begin = begin;
    result.end = end;
    result.praatStatus = L"Praat недоступен";
    if (Stopped(cancel)) return;
    try
    {
        const auto script = FindUp(fs::path(L"scripts") / L"praat_metrics.praat");
        const auto praat = FindUp(fs::path(L"tools") / L"praat" / L"Praat.exe");
        if (script.empty() || praat.empty())
        {
            result.praatStatus = L"Нет Praat: запустите setup_praat.cmd";
            return;
        }
        if (audio.rate < 8000 || !std::isfinite(result.begin) || !std::isfinite(result.end) ||
            result.begin < 0 || result.end <= result.begin ||
            result.end > double(audio.samples.size()) / audio.rate + 1e-6)
        {
            result.praatStatus = L"Недостаточно звука";
            return;
        }
        wchar_t tempFolder[MAX_PATH], tempName[MAX_PATH];
        DWORD length = GetTempPathW(MAX_PATH, tempFolder);
        if (!length || length >= MAX_PATH || !GetTempFileNameW(tempFolder, L"vpr", 0, tempName))
            throw std::runtime_error("Temporary file unavailable");
        TempFiles files{tempName, std::wstring(tempName) + L".wav", std::wstring(tempName) + L".metrics"};
        const size_t first = size_t(result.begin * audio.rate);
        const size_t last = std::min(audio.samples.size(), size_t(result.end * audio.rate));
        if (last <= first || last - first > UINT32_MAX)
            throw std::runtime_error("Invalid sample count");
        WriteWav(files.input, audio.samples.data() + first, last - first, audio.rate);
        switch (RunPraat(praat, script, files, live, cancel))
        {
        case Run::Completed: break;
        case Run::Cancelled: result.praatStatus = L"Анализ отменён"; return;
        case Run::Timeout: result.praatStatus = L"Praat: превышено время"; return;
        case Run::Failed: result.praatStatus = L"Ошибка Praat: setup_praat.cmd"; return;
        }
        std::ifstream output(files.output);
        output.imbue(std::locale::classic());
        std::string version, line;
        if (!std::getline(output, version) || version != "VOICELAB_PRAAT_3")
            throw std::runtime_error("Invalid Praat result");
        Result parsed;
        parsed.begin = begin;
        parsed.end = end;
        bool complete = false;
        while (std::getline(output, line))
        {
            std::istringstream record(line);
            record.imbue(std::locale::classic());
            std::string tag;
            if (!(record >> tag)) continue;
            if (tag == "END") { complete = true; break; }
            if (tag == "META")
            {
                if (!(record >> parsed.praatEngine >> parsed.praatVersion))
                    throw std::runtime_error("Invalid backend version");
            }
            else if (tag == "M")
            {
                AcousticMetric metric;
                int available;
                if (!(record >> metric.key >> available >> metric.value) ||
                    (available != 0 && available != 1) || !std::isfinite(metric.value) ||
                    parsed.Metric(metric.key))
                    throw std::runtime_error("Invalid metric");
                metric.available = available != 0;
                parsed.metrics.push_back(metric);
            }
            else if (tag == "F")
            {
                Frame frame;
                int hasHnr, hasIntensity;
                if (!(record >> frame.time >> frame.hz >> frame.confidence >> frame.db >>
                      hasHnr >> frame.hnrDb >> hasIntensity >> frame.intensityDb >>
                      frame.formants[0] >> frame.formants[1] >> frame.formants[2]))
                    throw std::runtime_error("Invalid frame");
                for (double value : {frame.time, frame.hz, frame.confidence, frame.db, frame.hnrDb,
                                     frame.intensityDb, frame.formants[0], frame.formants[1], frame.formants[2]})
                    if (!std::isfinite(value)) throw std::runtime_error("Non-finite frame");
                if (frame.time < 0 || frame.time > end - begin + 1e-6 || frame.hz < 0 ||
                    (hasHnr != 0 && hasHnr != 1) || (hasIntensity != 0 && hasIntensity != 1) ||
                    (!parsed.frames.empty() && frame.time + begin <= parsed.frames.back().time))
                    throw std::runtime_error("Invalid frame range");
                frame.hasHnr = hasHnr != 0;
                frame.hasIntensity = hasIntensity != 0;
                frame.time += begin;
                parsed.frames.push_back(frame);
            }
            else if (tag == "S")
            {
                Spectrogram spectrum;
                if (!(record >> spectrum.window >> spectrum.columns >> spectrum.rows >>
                      spectrum.firstTime >> spectrum.timeStep >> spectrum.firstFrequency >>
                      spectrum.frequencyStep >> spectrum.maximumFrequency))
                    throw std::runtime_error("Invalid spectral grid");
                for (double value : {spectrum.window, spectrum.firstTime, spectrum.timeStep,
                                     spectrum.firstFrequency, spectrum.frequencyStep, spectrum.maximumFrequency})
                    if (!std::isfinite(value)) throw std::runtime_error("Non-finite spectral grid");
                if (spectrum.columns < 1 || spectrum.columns > 1600 || spectrum.rows < 1 || spectrum.rows > 1024 ||
                    spectrum.firstTime < 0 || spectrum.timeStep <= 0 || spectrum.firstFrequency < 0 ||
                    spectrum.frequencyStep <= 0 || spectrum.maximumFrequency <= 0 ||
                    spectrum.maximumFrequency > audio.rate / 2.0 || parsed.spectrograms.size() >= 2 ||
                    (spectrum.window != .005 && spectrum.window != .025) ||
                    spectrum.firstTime + (spectrum.columns - 1) * spectrum.timeStep > end - begin + 1e-6 ||
                    spectrum.firstFrequency + (spectrum.rows - 1) * spectrum.frequencyStep > spectrum.maximumFrequency)
                    throw std::runtime_error("Invalid spectral bounds");
                for (const auto &other : parsed.spectrograms)
                    if (other.window == spectrum.window) throw std::runtime_error("Duplicate spectral grid");
                std::string rasterLine, hex, rasterTag, extra;
                if (!std::getline(output, rasterLine)) throw std::runtime_error("Missing spectral raster");
                std::istringstream raster(rasterLine);
                if (!(raster >> rasterTag >> hex) || rasterTag != "D" || (raster >> extra) ||
                    hex.size() != size_t(spectrum.columns) * spectrum.rows * 2)
                    throw std::runtime_error("Invalid spectral raster");
                auto digit = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    throw std::runtime_error("Invalid spectral pixel");
                };
                spectrum.levels.resize(hex.size() / 2);
                for (size_t i = 0; i < spectrum.levels.size(); ++i)
                    spectrum.levels[i] = uint8_t(digit(hex[2 * i]) * 16 + digit(hex[2 * i + 1]));
                spectrum.firstTime += begin;
                parsed.spectrograms.push_back(std::move(spectrum));
            }
            else if (tag == "W")
            {
                std::string key;
                if (!(record >> key)) throw std::runtime_error("Invalid warning");
                parsed.unavailableAnalyses.push_back(key);
            }
            else throw std::runtime_error("Unknown record");
            std::string extra;
            if (record >> extra) throw std::runtime_error("Trailing record data");
        }
        if (!complete || parsed.praatVersion.empty() || parsed.Value("duration", 0) <= 0 || parsed.frames.empty())
            throw std::runtime_error("Incomplete Praat result");
        parsed.mean = parsed.Value("f0_mean", 0);
        parsed.deviation = parsed.Value("f0_sd", 0);
        parsed.minimum = parsed.Value("f0_min", 0);
        parsed.maximum = parsed.Value("f0_max", 0);
        parsed.jitter = parsed.Value("jitter_local");
        parsed.shimmer = parsed.Value("shimmer_local");
        parsed.gne = parsed.Value("gne");
        parsed.voiced = parsed.Value("voiced_percent", 0);
        parsed.clipped = parsed.Value("clipped_percent", 0);
        parsed.rmsDb = parsed.Value("rms_dbfs", -120);
        const auto *hnr = parsed.Metric("hnr_mean");
        parsed.hasHnr = hnr && hnr->available;
        parsed.hnrDb = parsed.hasHnr ? hnr->value : 0;
        parsed.cycles = int(parsed.Value("period_count", 0));
        double strengths = 0;
        size_t voicedFrames = 0;
        for (const auto &frame : parsed.frames)
            if (frame.hz > 0) { strengths += frame.confidence; ++voicedFrames; }
        parsed.confidence = voicedFrames ? strengths / voicedFrames : 0;
        parsed.praatAvailable = true;
        parsed.praatStatus = parsed.unavailableAnalyses.empty() ? L"Praat" : L"Praat · часть данных недоступна";
        result = std::move(parsed);
    }
    catch (const std::exception &)
    {
        result.praatStatus = L"Ошибка запуска Praat";
    }
}
}
