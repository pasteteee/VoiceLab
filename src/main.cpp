#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include "analysis.h"
#include "praat.h"
#include "praat_catalog.h"
#include "metric_help.h"
#include "editor.h"
#include "insights.h"
#include "coach.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <commdlg.h>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mmsystem.h>
#include <sstream>
#include <string>
#include <vector>
#include <windowsx.h>
// gdiplus.h expects min/max macros; NOMINMAX removes them.
namespace Gdiplus
{
using std::max;
using std::min;
} // namespace Gdiplus
#include <gdiplus.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")
#include <mmdeviceapi.h>
#include <propsys.h>
#ifndef DRV_QUERYFUNCTIONINSTANCEID
#define DRV_QUERYFUNCTIONINSTANCEID (DRV_RESERVED + 17)
#define DRV_QUERYFUNCTIONINSTANCEIDSIZE (DRV_RESERVED + 18)
#endif
namespace gp = Gdiplus;

constexpr UINT ANALYZED = WM_APP + 1;
constexpr UINT_PTR ANIMATION = 2;
enum Command
{
    OPEN = 101,
    RECORD,
    PLAY,
    SAVE,
    EXPORT,
    HELP,
    CROP,
    ERASE,
    SILENCE,
    FADEIN,
    FADEOUT,
    NORMALIZE,
    UNDO,
    REDO,
    ZOOMIN,
    ZOOMOUT,
    ZOOMFIT,
    GOAL_OVERVIEW,
    GOAL_STEADY,
    GOAL_SPEECH,
    FIND_STEADY,
    NORMALIZE_PEAK,
    REMEMBER_REFERENCE,
    NOTE_PREV,
    NOTE_NEXT,
    NOTE_AUTO,
    NOTE_PLAY,
    DIARY,
    VIEW_GRAPHS,
    VIEW_SPECTROGRAM,
    SPECTRUM_5MS,
    SPECTRUM_25MS,
    SPECTRUM_FORMANTS,
    MIC_MENU,
    MIC_PANEL
};

// ---------- Palette: warm paper background, one petrol accent ----------
struct Rgb
{
    BYTE r, g, b;
    COLORREF Ref() const
    {
        return RGB(r, g, b);
    }
    gp::Color C(BYTE a = 255) const
    {
        return gp::Color(a, r, g, b);
    }
};
const Rgb kBg{246, 245, 242}, kCard{255, 255, 255}, kLine{229, 227, 222}, kInk{32, 35, 40}, kMuted{108, 112, 118},
    kFaint{165, 168, 172}, kAccent{20, 108, 128}, kAccentSoft{225, 239, 242}, kRec{212, 72, 66},
    kPitch{205, 112, 36}, kGood{52, 138, 88}, kWarn{204, 146, 36}, kBad{200, 74, 64}, kSoft{241, 240, 236};

// ---------- State ----------
HWND window;
HINSTANCE instance;
double dpi = 1;
int S(double v)
{
    return int(std::lround(v * dpi));
}
HFONT fTitle, fHead, fBody, fSmall, fBig, fHuge, fIcon, fIconSmall;
voice::Audio audio;
voice::Result result;
voice::Everyday daily;
double peakCache = 1;
std::wstring source = L"Новая запись",
             status = L"Нажмите «Запись» или откройте WAV-файл";
HANDLE worker = nullptr;
std::atomic_bool cancel = false;
bool busy = false, pendingAnalysis = false, recording = false, playing = false, toneOnly = false;
double selStart = 0, selEnd = 0, cursorTime = 0, anchor = 0;
double viewStart = 0, viewEnd = 1, goalStart = 0, goalEnd = 1;
bool zooming = false;
std::vector<voice::Audio> undoStack, redoStack;
voice::Goal goal = voice::Goal::Overview, referenceGoal = voice::Goal::Overview;
voice::Coaching coaching = voice::Coach(result, goal);
std::unique_ptr<voice::Result> reference;
std::wstring referenceTitle, referenceComparison;
int panelScroll = 0, panelScrollMax = 0;
RECT panelBody{};
std::array<bool, 6> panelDetails{};
std::array<int, 6> panelAnchors{};
constexpr int DETAIL_BASE = 1000, JUMP_BASE = 1100, MIC_BASE = 1200;
bool spectralView = false, showFormants = true;
int spectralWindow = 0;
double hoverFrequency = -1, spectralMaximumFrequency = 5000;
std::array<std::unique_ptr<gp::Bitmap>, 2> spectralImages;
int targetMidi = -1;
int clientW = 1280, clientH = 820;

struct Point
{
    double t, hz, hnr, db;
};
std::vector<Point> track; // analysis of the selected part, for charts

// Microphone: a ring of short buffers so that charts can update while recording.
constexpr int kRate = 16000, kChunk = 400, kBuffers = 16;
constexpr double kMaxRecord = 120;
HWAVEIN input = nullptr;
std::array<WAVEHDR, kBuffers> inHeaders{};
std::array<std::vector<short>, kBuffers> inData;
int nextBuffer = 0;
std::vector<double> recorded;
std::vector<Point> live;
size_t liveDone = 0;
struct LiveJob
{
    voice::Audio data;
    voice::Result output;
    double offset = 0;
};
std::unique_ptr<LiveJob> liveJob;
HANDLE liveWorker = nullptr;
std::atomic_bool liveCancel{true};
bool liveFailed = false;
double levelDb = -90;
ULONGLONG recordTick = 0;

// Input device choice. The name is stored rather than the waveIn index: indices shift when devices come and go.
struct MicDevice
{
    UINT id;
    std::wstring name;
};
std::vector<MicDevice> micDevices;
std::wstring micName; // empty = Windows default device
bool micMenuOpen = false;

HWAVEOUT output = nullptr;
WAVEHDR outHeader{};
std::vector<short> playback;
double playFrom = 0;
int playRate = 16000;

struct DiaryEntry
{
    std::string when;
    double score, hnr, jitter, shimmer, phonation, hz;
};
std::vector<DiaryEntry> diary;

// Hit-test geometry, filled during painting
struct Button
{
    int id;
    RECT r;
    std::wstring hint;
    bool enabled;
};
std::vector<Button> buttons;
int hoverId = 0, pressId = 0;
RECT waveRect{}, overviewRect{}, chartsRect{}, plotArea{};
double chartT0 = 0, chartT1 = 1;
enum class Drag
{
    None,
    Select,
    EdgeLeft,
    EdgeRight,
    Pan,
    Overview
} drag = Drag::None;
POINT dragPoint{};
double dragViewStart = 0;
double hoverTime = -1;
bool mouseTracked = false;

// ---------- Small helpers ----------
std::wstring Num(double v, int digits = 1)
{
    wchar_t b[64];
    swprintf_s(b, L"%.*f", digits, v);
    for (auto &c : b)
        if (c == L'.')
            c = L',';
    return b;
}
std::wstring Clock(double s)
{
    int m = int(s / 60);
    wchar_t b[32];
    swprintf_s(b, L"%d:%04.1f", m, s - m * 60);
    for (auto &c : b)
        if (c == L'.')
            c = L',';
    return b;
}
double Duration()
{
    return audio.samples.empty() ? 0 : double(audio.samples.size()) / audio.rate;
}
bool HasSelection()
{
    return selEnd - selStart >= 0.02;
}
void Refresh()
{
    InvalidateRect(window, nullptr, FALSE);
}
bool Animating()
{
    return recording || playing || busy || zooming;
}
void UpdateTimer()
{
    if (Animating())
        SetTimer(window, ANIMATION, 16, nullptr);
    else
        KillTimer(window, ANIMATION);
}
void Error(const std::wstring &s)
{
    MessageBoxW(window, s.c_str(), L"Voice Lab", MB_OK | MB_ICONWARNING);
}
std::wstring Widen(const std::string &s)
{
    int count = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(count, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), count);
    return w;
}
std::string Narrow(const std::wstring &w)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), size, nullptr, nullptr);
    return s;
}
std::wstring Choose(bool save, const wchar_t *filter, const wchar_t *ext)
{
    wchar_t path[32768] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = window;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = 32768;
    ofn.lpstrDefExt = ext;
    ofn.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn))
        return path;
    return {};
}

// ---------- Voice diary (%APPDATA%\VoiceLab\diary.csv) ----------
std::filesystem::path DiaryPath()
{
    wchar_t buffer[MAX_PATH] = {};
    GetEnvironmentVariableW(L"APPDATA", buffer, MAX_PATH);
    return std::filesystem::path(buffer) / L"VoiceLab" / L"diary.csv";
}
void LoadDiary()
{
    diary.clear();
    std::ifstream f(DiaryPath());
    std::string line;
    while (std::getline(f, line))
    {
        std::stringstream s(line);
        DiaryEntry e{};
        std::string cell;
        std::vector<std::string> cells;
        while (std::getline(s, cell, ';'))
            cells.push_back(cell);
        if (cells.size() < 7)
            continue;
        try
        {
            e.when = cells[0];
            e.score = std::stod(cells[1]);
            e.hnr = std::stod(cells[2]);
            e.jitter = std::stod(cells[3]);
            e.shimmer = std::stod(cells[4]);
            e.phonation = std::stod(cells[5]);
            e.hz = std::stod(cells[6]);
            diary.push_back(e);
        }
        catch (...)
        {
        }
    }
}
void AddDiary()
{
    if (daily.clarityScore < 0)
        return;
    time_t now = time(nullptr);
    tm local{};
    localtime_s(&local, &now);
    char when[32];
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &local);
    DiaryEntry e{when, daily.clarityScore, result.hnrDb, result.jitter, result.shimmer, daily.phonation, result.mean};
    std::error_code ec;
    std::filesystem::create_directories(DiaryPath().parent_path(), ec);
    std::ofstream f(DiaryPath(), std::ios::app);
    f << e.when << ';' << e.score << ';' << e.hnr << ';' << e.jitter << ';' << e.shimmer << ';' << e.phonation
      << ';' << e.hz << '\n';
    if (!f)
    {
        Error(L"Не удалось записать дневник голоса");
        return;
    }
    diary.push_back(e);
    status = L"Проверка сохранена в дневник";
}

// ---------- Input devices ----------
std::filesystem::path MicSettingPath()
{
    return DiaryPath().parent_path() / L"input_device.txt";
}
void LoadMicSetting()
{
    std::ifstream f(MicSettingPath(), std::ios::binary);
    std::string line;
    if (std::getline(f, line))
    {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();
        micName = Widen(line);
    }
}
void SaveMicSetting()
{
    std::error_code ec;
    std::filesystem::create_directories(MicSettingPath().parent_path(), ec);
    std::ofstream f(MicSettingPath(), std::ios::binary | std::ios::trunc);
    f << Narrow(micName);
}
// waveIn names are cut to 31 characters; the Core Audio endpoint carries the full friendly name.
std::wstring EndpointName(UINT id, IMMDeviceEnumerator *enumerator)
{
    static const PROPERTYKEY kFriendlyName{
        {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
    if (!enumerator)
        return {};
    ULONG size = 0;
    auto device = reinterpret_cast<HWAVEIN>(UINT_PTR(id));
    if (waveInMessage(device, DRV_QUERYFUNCTIONINSTANCEIDSIZE, DWORD_PTR(&size), 0) != MMSYSERR_NOERROR || !size)
        return {};
    std::wstring endpoint(size / sizeof(wchar_t) + 1, L'\0');
    if (waveInMessage(device, DRV_QUERYFUNCTIONINSTANCEID, DWORD_PTR(endpoint.data()), size) != MMSYSERR_NOERROR)
        return {};
    std::wstring name;
    IMMDevice *mm = nullptr;
    if (SUCCEEDED(enumerator->GetDevice(endpoint.c_str(), &mm)))
    {
        IPropertyStore *store = nullptr;
        if (SUCCEEDED(mm->OpenPropertyStore(STGM_READ, &store)))
        {
            PROPVARIANT value;
            PropVariantInit(&value);
            if (SUCCEEDED(store->GetValue(kFriendlyName, &value)) && value.vt == VT_LPWSTR && value.pwszVal)
                name = value.pwszVal;
            PropVariantClear(&value);
            store->Release();
        }
        mm->Release();
    }
    return name;
}
void EnumerateMics()
{
    micDevices.clear();
    IMMDeviceEnumerator *enumerator = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                     reinterpret_cast<void **>(&enumerator));
    UINT count = waveInGetNumDevs();
    for (UINT i = 0; i < count; ++i)
    {
        WAVEINCAPSW caps{};
        if (waveInGetDevCapsW(i, &caps, sizeof(caps)) != MMSYSERR_NOERROR)
            continue;
        std::wstring name = EndpointName(i, enumerator);
        micDevices.push_back({i, name.empty() ? caps.szPname : name});
    }
    if (enumerator)
        enumerator->Release();
}
std::wstring MicLabel()
{
    return micName.empty() ? L"устройство Windows по умолчанию" : micName;
}

// ---------- Analysis worker ----------
struct Job
{
    voice::Audio data;
    double first, last;
    voice::Result output;
    std::wstring error;
};
std::unique_ptr<Job> job;
DWORD WINAPI AnalyzeThread(void *param)
{
    auto j = static_cast<Job *>(param);
    try
    {
        j->output.begin = j->first;
        j->output.end = j->last;
        voice::ApplyPraat(j->data, j->output, &cancel);
    }
    catch (const std::exception &e)
    {
        j->error = L"Не удалось выполнить анализ.\n\n" + Widen(e.what());
    }
    catch (...)
    {
        j->error = L"Недостаточно ресурсов для анализа";
    }
    PostMessageW(window, ANALYZED, 0, 0);
    return 0;
}
void UpdateCoaching()
{
    coaching = voice::Coach(result, goal);
    referenceComparison = !reference ? L""
        : referenceGoal != goal ? L"Образец сохранён для другой задачи. Вернитесь к ней или замените образец."
        : voice::CompareAttempts(result, *reference, goal);
}
void BuildTrack()
{
    for (auto &image : spectralImages) image.reset();
    track.clear();
    for (auto &f : result.frames)
        track.push_back({f.time, f.hz, f.hasHnr ? f.hnrDb : NAN, f.db});
    daily = voice::Daily(result, targetMidi);
    UpdateCoaching();
}
void Analyze()
{
    if (audio.samples.empty() || recording)
        return;
    if (busy)
    {
        // A newer request supersedes the running one.
        cancel = true;
        pendingAnalysis = true;
        return;
    }
    job = std::make_unique<Job>();
    job->data = audio;
    job->first = HasSelection() ? selStart : 0;
    job->last = HasSelection() ? selEnd : Duration();
    if (job->last - job->first < 0.04)
    {
        job.reset();
        status = L"Слишком короткий участок для анализа";
        return;
    }
    cancel = false;
    busy = true;
    worker = CreateThread(nullptr, 0, AnalyzeThread, job.get(), 0, nullptr);
    if (!worker)
    {
        busy = false;
        job.reset();
        status = L"Не удалось запустить анализ";
    }
    UpdateTimer();
    Refresh();
}

// ---------- View (zoom / scroll) ----------
double MinSpan()
{
    return std::max(48.0 / std::max(audio.rate, 1), 0.002);
}
void ClampRange(double &a, double &b)
{
    double dur = Duration();
    if (dur <= 0)
    {
        a = 0;
        b = 1;
        return;
    }
    double span = std::clamp(b - a, std::min(MinSpan(), dur), dur);
    a = std::clamp(a, 0.0, dur - span);
    b = a + span;
}
void SetView(double a, double b, bool animate = true)
{
    ClampRange(a, b);
    goalStart = a;
    goalEnd = b;
    if (!animate)
    {
        viewStart = a;
        viewEnd = b;
        zooming = false;
    }
    else
        zooming = true;
    UpdateTimer();
    Refresh();
}
void ZoomAt(double t, double factor)
{
    double a = goalStart, b = goalEnd;
    SetView(t - (t - a) * factor, t + (b - t) * factor);
}
void Pan(double fraction)
{
    double span = goalEnd - goalStart;
    SetView(goalStart + span * fraction, goalEnd + span * fraction);
}
void FitView()
{
    SetView(0, std::max(Duration(), 0.001));
}
double TimeAt(int x)
{
    double w = std::max<LONG>(1, waveRect.right - waveRect.left);
    return viewStart + (x - waveRect.left) / w * (viewEnd - viewStart);
}
float XAt(double t)
{
    double w = waveRect.right - waveRect.left;
    return float(waveRect.left + (t - viewStart) / (viewEnd - viewStart) * w);
}
void AudioChanged(bool resetView)
{
    peakCache = 0;
    for (double v : audio.samples)
        peakCache = std::max(peakCache, std::abs(v));
    double dur = Duration();
    selStart = std::clamp(selStart, 0.0, dur);
    selEnd = std::clamp(selEnd, 0.0, dur);
    cursorTime = std::clamp(cursorTime, 0.0, dur);
    if (resetView)
        SetView(0, std::max(dur, 0.001), false);
    else
        SetView(goalStart, goalEnd, false);
    Analyze();
}

// ---------- Playback ----------
void StopPlayback()
{
    if (output)
    {
        waveOutReset(output);
        waveOutUnprepareHeader(output, &outHeader, sizeof(outHeader));
        waveOutClose(output);
        output = nullptr;
    }
    playing = toneOnly = false;
    playback.clear();
    UpdateTimer();
    Refresh();
}
bool StartOutput(int rate)
{
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 1, DWORD(rate), DWORD(rate * 2), 2, 16, 0};
    if (waveOutOpen(&output, WAVE_MAPPER, &fmt, DWORD_PTR(window), 0, CALLBACK_WINDOW))
    {
        output = nullptr;
        Error(L"Не удалось открыть устройство воспроизведения");
        return false;
    }
    outHeader = {};
    outHeader.lpData = (LPSTR)playback.data();
    outHeader.dwBufferLength = DWORD(playback.size() * 2);
    if (waveOutPrepareHeader(output, &outHeader, sizeof(outHeader)) ||
        waveOutWrite(output, &outHeader, sizeof(outHeader)))
    {
        StopPlayback();
        Error(L"Не удалось воспроизвести звук");
        return false;
    }
    playRate = rate;
    playing = true;
    UpdateTimer();
    Refresh();
    return true;
}
void Play()
{
    if (playing)
    {
        StopPlayback();
        return;
    }
    if (audio.samples.empty())
        return;
    double a = HasSelection() ? selStart : (cursorTime < Duration() - 0.05 ? cursorTime : 0);
    double b = HasSelection() ? selEnd : Duration();
    playback.clear();
    for (size_t i = size_t(a * audio.rate); i < std::min(audio.samples.size(), size_t(b * audio.rate)); ++i)
        playback.push_back(short(std::clamp(audio.samples[i], -1.0, 32767.0 / 32768) * 32768));
    if (playback.empty())
        return;
    playFrom = a;
    toneOnly = false;
    StartOutput(audio.rate);
}
double PlayheadTime()
{
    if (!playing || !output || toneOnly)
        return -1;
    MMTIME t{};
    t.wType = TIME_SAMPLES;
    waveOutGetPosition(output, &t, sizeof(t));
    return playFrom + double(t.u.sample) / playRate;
}
// Reference tone: fundamental with two soft harmonics, smooth attack and release.
void PlayNote(int midi)
{
    if (playing)
        StopPlayback();
    const int rate = 22050;
    const double hz = voice::NoteHz(midi), length = 1.6;
    playback.resize(size_t(rate * length));
    for (size_t i = 0; i < playback.size(); ++i)
    {
        double t = double(i) / rate;
        double env = std::min(1.0, t / 0.04) * std::min(1.0, (length - t) / 0.35);
        double v = std::sin(2 * 3.14159265358979 * hz * t) + 0.3 * std::sin(4 * 3.14159265358979 * hz * t) +
                   0.12 * std::sin(6 * 3.14159265358979 * hz * t);
        playback[i] = short(v * env * 0.45 * 32767 / 1.42);
    }
    toneOnly = true;
    StartOutput(rate);
    status = L"Звучит нота " + voice::NoteName(midi) + L" — " + Num(hz, 1) + L" Гц";
}

// ---------- Recording ----------
DWORD WINAPI LiveThread(void *param)
{
    auto *j = static_cast<LiveJob *>(param);
    j->output.end = double(j->data.samples.size()) / j->data.rate;
    voice::ApplyPraat(j->data, j->output, &liveCancel, true);
    return 0;
}
void StopLive()
{
    liveCancel = true;
    if (liveWorker)
    {
        WaitForSingleObject(liveWorker, INFINITE);
        CloseHandle(liveWorker);
        liveWorker = nullptr;
    }
    liveJob.reset();
}
void ProcessLive()
{
    if (liveCancel.load() || liveFailed) return;
    if (liveWorker && WaitForSingleObject(liveWorker, 0) == WAIT_OBJECT_0)
    {
        CloseHandle(liveWorker);
        liveWorker = nullptr;
        if (liveJob->output.praatAvailable)
        {
            levelDb = liveJob->output.Value("peak_dbfs", -120);
            for (const auto &frame : liveJob->output.frames)
            {
                double t = frame.time + liveJob->offset;
                if (live.empty() || t > live.back().t + 1e-6)
                    live.push_back({t, frame.hz, frame.hasHnr ? frame.hnrDb : NAN, frame.db});
            }
        }
        else
        {
            liveFailed = true;
            status = L"Запись идёт; анализ Praat недоступен: " + liveJob->output.praatStatus;
        }
        liveJob.reset();
    }
    // A single worker analyzes the latest 0.7 s; audio capture never waits for Praat.
    if (!liveWorker && recorded.size() >= size_t(kRate * 0.4) && recorded.size() - liveDone >= kRate / 8)
    {
        size_t first = recorded.size() > size_t(kRate * 0.7) ? recorded.size() - size_t(kRate * 0.7) : 0;
        liveJob = std::make_unique<LiveJob>();
        liveJob->data.rate = kRate;
        liveJob->data.samples.assign(recorded.begin() + first, recorded.end());
        liveJob->offset = double(first) / kRate;
        liveDone = recorded.size();
        liveWorker = CreateThread(nullptr, 0, LiveThread, liveJob.get(), 0, nullptr);
        if (!liveWorker)
        {
            liveJob.reset();
            liveFailed = true;
            status = L"Не удалось запустить анализ Praat во время записи";
        }
    }
}
void Consume(WAVEHDR &h)
{
    auto data = reinterpret_cast<short *>(h.lpData);
    size_t count = h.dwBytesRecorded / 2;
    const size_t maximum = size_t(kRate * kMaxRecord);
    count = std::min(count, maximum - std::min(maximum, recorded.size()));
    for (size_t i = 0; i < count; ++i)
        recorded.push_back(data[i] / 32768.0);
    h.dwBytesRecorded = 0;
    ProcessLive();
}
void CloseInput()
{
    StopLive();
    if (!input)
        return;
    waveInReset(input);
    for (auto &h : inHeaders)
        waveInUnprepareHeader(input, &h, sizeof(h));
    waveInClose(input);
    input = nullptr;
}
void StopRecording()
{
    if (!input)
        return;
    StopLive();
    waveInReset(input);
    // After reset every buffer is returned; harvest them in queue order.
    for (int k = 0; k < kBuffers; ++k)
    {
        auto &h = inHeaders[(nextBuffer + k) % kBuffers];
        if ((h.dwFlags & WHDR_DONE) && h.dwBytesRecorded)
            Consume(h);
    }
    CloseInput();
    recording = false;
    UpdateTimer();
    if (recorded.size() >= kRate / 2)
    {
        if (!audio.samples.empty())
        {
            undoStack.push_back(audio);
            redoStack.clear();
        }
        audio.rate = kRate;
        audio.samples = std::move(recorded);
        source = L"Запись с микрофона";
        selStart = selEnd = cursorTime = 0;
        status = L"Запись готова: " + Num(Duration(), 1) + L" с. Выделите участок мышью, чтобы изучить или "
                                                              L"отредактировать его.";
        AudioChanged(true);
    }
    else
    {
        status = L"Запись слишком короткая — нужно хотя бы полсекунды.";
        BuildTrack();
    }
    recorded.clear();
    live.clear();
    Refresh();
}
void Record()
{
    if (recording)
    {
        StopRecording();
        return;
    }
    if (playing)
        StopPlayback();
    micMenuOpen = false;
    UINT device = WAVE_MAPPER;
    bool missing = false;
    if (!micName.empty())
    {
        EnumerateMics();
        auto found = std::find_if(micDevices.begin(), micDevices.end(),
                                  [](const MicDevice &d) { return d.name == micName; });
        if (found != micDevices.end())
            device = found->id;
        else
            missing = true;
    }
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 1, kRate, kRate * 2, 2, 16, 0};
    if (waveInOpen(&input, device, &fmt, DWORD_PTR(window), 0, CALLBACK_WINDOW))
    {
        input = nullptr;
        Error(L"Устройство ввода недоступно: " + MicLabel() +
              L".\n\nПроверьте подключение, выберите другое устройство в списке рядом с кнопкой записи и "
              L"разрешение Windows на доступ к микрофону.");
        return;
    }
    recorded.clear();
    recorded.reserve(size_t(kRate * 30));
    live.clear();
    liveDone = 0;
    liveCancel = false;
    liveFailed = false;
    nextBuffer = 0;
    levelDb = -90;
    bool ok = true;
    for (int i = 0; i < kBuffers && ok; ++i)
    {
        inData[i].assign(kChunk, 0);
        inHeaders[i] = {};
        inHeaders[i].lpData = (LPSTR)inData[i].data();
        inHeaders[i].dwBufferLength = kChunk * 2;
        ok = !waveInPrepareHeader(input, &inHeaders[i], sizeof(WAVEHDR)) &&
             !waveInAddBuffer(input, &inHeaders[i], sizeof(WAVEHDR));
    }
    if (!ok || waveInStart(input))
    {
        CloseInput();
        Error(L"Не удалось начать запись");
        return;
    }
    recording = true;
    recordTick = GetTickCount64();
    status = goal == voice::Goal::Steady ? L"Тяните удобную ноту 3–5 секунд на одной громкости"
             : goal == voice::Goal::Speech ? L"Говорите как обычно: перескажите день или отрепетируйте выступление"
                                  : L"Идёт запись. Нажмите «Стоп» или пробел, чтобы закончить";
    if (missing)
        status = L"«" + micName + L"» не найдено — запись идёт с устройства Windows по умолчанию";
    UpdateTimer();
    Refresh();
}
double RecordedTime()
{
    // Interpolate between 25 ms buffers so the animation scrolls smoothly.
    double byData = double(recorded.size()) / kRate;
    double byClock = (GetTickCount64() - recordTick) / 1000.0;
    return std::clamp(byClock, byData, byData + 0.05);
}

// ---------- Editing ----------
void Edit(int id)
{
    if (audio.samples.empty() || recording || playing)
        return;
    if (id != NORMALIZE && id != NORMALIZE_PEAK && !HasSelection())
    {
        status = L"Сначала выделите участок мышью";
        Refresh();
        return;
    }
    double a = HasSelection() ? selStart : 0, b = HasSelection() ? selEnd : Duration();
    undoStack.push_back(audio);
    if (undoStack.size() > 20)
        undoStack.erase(undoStack.begin());
    redoStack.clear();
    switch (id)
    {
    case CROP:
        voice::edit::Crop(audio, a, b);
        selStart = selEnd = cursorTime = 0;
        status = L"Оставлен только выделенный участок";
        AudioChanged(true);
        return;
    case ERASE:
        voice::edit::Erase(audio, a, b);
        selStart = selEnd = cursorTime = a;
        status = L"Участок удалён";
        break;
    case SILENCE:
        voice::edit::Silence(audio, a, b);
        status = L"Участок заглушён";
        break;
    case FADEIN:
        voice::edit::Fade(audio, a, b, true);
        status = L"Добавлено плавное появление";
        break;
    case FADEOUT:
        voice::edit::Fade(audio, a, b, false);
        status = L"Добавлено плавное затухание";
        break;
    case NORMALIZE:
    case NORMALIZE_PEAK: {
        double gain = voice::edit::Normalize(audio, a, b, id == NORMALIZE_PEAK ? -3 : -1);
        status = L"Громкость выровнена: " + (gain >= 1 ? L"+" : std::wstring()) +
                 Num(20 * std::log10(std::max(gain, 1e-9)), 1) + L" дБ";
        break;
    }
    }
    AudioChanged(false);
}
void UndoRedo(bool undo)
{
    auto &from = undo ? undoStack : redoStack;
    auto &to = undo ? redoStack : undoStack;
    if (from.empty() || recording || playing)
        return;
    to.push_back(std::move(audio));
    audio = std::move(from.back());
    from.pop_back();
    status = undo ? L"Действие отменено" : L"Действие повторено";
    AudioChanged(std::abs(Duration() - (goalEnd - goalStart)) < 1e-9 || goalEnd > Duration());
}

// ---------- Drawing primitives ----------
HDC dc;
gp::Graphics *g;
gp::RectF RF(const RECT &r)
{
    return gp::RectF(float(r.left), float(r.top), float(r.right - r.left), float(r.bottom - r.top));
}
void RoundPath(gp::GraphicsPath &p, gp::RectF r, float radius)
{
    float d = std::min({radius * 2, r.Width, r.Height});
    if (d <= 0.5f)
    {
        p.AddRectangle(r);
        return;
    }
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    p.CloseFigure();
}
void Round(const RECT &r, float radius, gp::Color fill, gp::Color border = gp::Color(0, 0, 0, 0), float width = 1)
{
    gp::GraphicsPath p;
    gp::RectF f = RF(r);
    if (border.GetA())
    {
        f.X += 0.5f;
        f.Y += 0.5f;
        f.Width -= 1;
        f.Height -= 1;
    }
    RoundPath(p, f, radius);
    if (fill.GetA())
    {
        gp::SolidBrush b(fill);
        g->FillPath(&b, &p);
    }
    if (border.GetA())
    {
        gp::Pen pen(border, width);
        g->DrawPath(&pen, &p);
    }
}
void Box(gp::Color c, gp::RectF r)
{
    gp::SolidBrush b(c);
    g->FillRectangle(&b, r);
}
void Box(gp::Color c, float x, float y, float w, float h)
{
    Box(c, gp::RectF(x, y, w, h));
}
void Line(float x, float y, float xx, float yy, gp::Color c, float width = 1)
{
    gp::Pen p(c, width);
    p.SetStartCap(gp::LineCapRound);
    p.SetEndCap(gp::LineCapRound);
    g->DrawLine(&p, x, y, xx, yy);
}
void Dot(float x, float y, float radius, gp::Color c)
{
    gp::SolidBrush b(c);
    g->FillEllipse(&b, x - radius, y - radius, radius * 2, radius * 2);
}
void Text(RECT r, const std::wstring &s, HFONT f, Rgb color,
          UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS)
{
    g->Flush(gp::FlushIntentionSync);
    auto old = SelectObject(dc, f);
    SetTextColor(dc, color.Ref());
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s.c_str(), -1, &r, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}
int TextWidth(const std::wstring &s, HFONT f)
{
    auto old = SelectObject(dc, f);
    SIZE size{};
    GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size);
    SelectObject(dc, old);
    return size.cx;
}
RECT Rc(int x, int y, int w, int h)
{
    return {x, y, x + w, y + h};
}
double Seconds()
{
    return GetTickCount64() / 1000.0;
}

enum Style
{
    Ghost,
    Primary,
    Danger,
    Outline,
    Segment
};
void Btn(int id, RECT r, const std::wstring &text, Style style, bool enabled = true, const wchar_t *icon = nullptr,
         const std::wstring &hint = L"", bool active = false)
{
    buttons.push_back({id, r, hint, enabled});
    bool hot = enabled && hoverId == id, down = hot && pressId == id;
    Rgb fg = enabled ? kInk : kFaint;
    float radius = float(S(7));
    switch (style)
    {
    case Ghost:
        if (hot)
            Round(r, radius, gp::Color(down ? 28 : 15, 0, 0, 0));
        break;
    case Outline:
        Round(r, radius, hot ? kSoft.C() : kCard.C(), kLine.C());
        break;
    case Primary:
        Round(r, radius, enabled ? (hot ? gp::Color(255, 14, 92, 110) : kAccent.C()) : kLine.C());
        fg = kCard;
        break;
    case Danger:
        Round(r, float((r.bottom - r.top) / 2), hot ? gp::Color(255, 190, 56, 52) : kRec.C());
        fg = kCard;
        break;
    case Segment:
        if (active)
            Round(r, radius, kCard.C(), kLine.C());
        else if (hot)
            Round(r, radius, gp::Color(12, 0, 0, 0));
        fg = active ? kInk : (enabled ? kMuted : kFaint);
        break;
    }
    int iw = icon ? S(16) : 0, gap = icon && !text.empty() ? S(7) : 0;
    int tw = text.empty() ? 0 : TextWidth(text, fBody);
    int x = (r.left + r.right - iw - gap - tw) / 2;
    if (icon)
        Text({x, r.top, x + iw, r.bottom}, icon, fIconSmall, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (!text.empty())
        Text({x + iw + gap, r.top, x + iw + gap + tw + 2, r.bottom}, text, fBody, fg,
             DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}
int BtnWidth(const std::wstring &text, bool icon)
{
    return TextWidth(text, fBody) + (icon ? S(16 + 7) : 0) + S(24);
}
void Card(const RECT &r)
{
    Round({r.left, r.top + 1, r.right, r.bottom + 1}, float(S(12)), gp::Color(10, 0, 0, 0));
    Round(r, float(S(12)), kCard.C(), kLine.C());
}

// ---------- Record split button + input device menu ----------
RECT micAnchor{};
void DrawRecordSplit(const RECT &r)
{
    micAnchor = r;
    int arrowW = S(38);
    RECT main = {r.left, r.top, r.right - arrowW, r.bottom}, arrow = {r.right - arrowW, r.top, r.right, r.bottom};
    bool recEnabled = !busy || recording, menuEnabled = !recording;
    buttons.push_back({RECORD, main, L"Запись (R) · " + MicLabel(), recEnabled});
    buttons.push_back({MIC_MENU, arrow, L"Выбрать устройство ввода · сейчас: " + MicLabel(), menuEnabled});
    float radius = float((r.bottom - r.top) / 2);
    Round(r, radius, kRec.C());
    auto shade = [&](const RECT &part, BYTE alpha) {
        if (!alpha) return;
        g->SetClip(RF(part));
        Round(r, radius, gp::Color(alpha, 60, 0, 0));
        g->ResetClip();
    };
    auto alphaFor = [&](int id, bool enabled, bool held) -> BYTE {
        if (!enabled) return 0;
        if (held || (hoverId == id && pressId == id)) return 70;
        return hoverId == id ? 38 : 0;
    };
    shade(main, alphaFor(RECORD, recEnabled, false));
    shade(arrow, alphaFor(MIC_MENU, menuEnabled, micMenuOpen));
    Line(float(main.right), float(r.top + S(9)), float(main.right), float(r.bottom - S(9)),
         gp::Color(menuEnabled ? 110 : 60, 255, 255, 255));
    // Label: icon + text centred in the main part
    const wchar_t *icon = recording ? L"" : L"";
    std::wstring text = recording ? L"Стоп" : L"Запись";
    int iw = S(16), gap = S(7), tw = TextWidth(text, fBody);
    int x = (main.left + main.right - iw - gap - tw) / 2 + S(2);
    Text({x, r.top, x + iw, r.bottom}, icon, fIconSmall, kCard, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    Text({x + iw + gap, r.top, x + iw + gap + tw + 2, r.bottom}, text, fBody, kCard,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    Rgb chevron = menuEnabled ? kCard : Rgb{240, 180, 176};
    Text({arrow.left - S(2), r.top + (micMenuOpen ? -S(1) : S(1)), arrow.right - S(2), r.bottom},
         micMenuOpen ? L"" : L"", fIconSmall, chevron, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
void DrawMicMenu()
{
    if (!micMenuOpen)
        return;
    int itemH = S(40), pad = S(6), headH = S(30);
    int count = int(micDevices.size()) + 1;
    int width = S(300);
    std::vector<std::wstring> names{L"По умолчанию (Windows)"};
    for (auto &d : micDevices)
        names.push_back(d.name);
    for (auto &n : names)
        width = std::max(width, TextWidth(n, fBody) + S(84));
    width = std::min(width, std::max(S(300), clientW - S(32)));
    int left = std::clamp(int(micAnchor.left), S(16), std::max(S(16), clientW - S(16) - width));
    RECT panel = Rc(left, micAnchor.bottom + S(8), width, headH + count * itemH + pad * 2 + S(4));
    // Soft layered shadow, then card
    for (int i = 3; i >= 1; --i)
        Round({panel.left - i, panel.top + i, panel.right + i, panel.bottom + i * 2}, float(S(12) + i),
              gp::Color(BYTE(10 + (3 - i) * 4), 0, 0, 0));
    Round(panel, float(S(12)), kCard.C(), kLine.C());
    buttons.push_back({MIC_PANEL, panel, L"Устройство ввода для записи", false});
    Text({panel.left + S(16), panel.top + pad, panel.right - S(16), panel.top + pad + headH}, L"УСТРОЙСТВО ВВОДА",
         fSmall, kFaint);
    bool anySelected = false;
    for (auto &d : micDevices)
        anySelected = anySelected || d.name == micName;
    int y = panel.top + pad + headH;
    for (int i = 0; i < count; ++i)
    {
        RECT item = {panel.left + pad, y, panel.right - pad, y + itemH};
        int id = MIC_BASE + i;
        bool selected = i == 0 ? (micName.empty() || !anySelected) : micDevices[i - 1].name == micName;
        bool hot = hoverId == id;
        buttons.push_back({id, item, i == 0 ? L"Использовать устройство, выбранное в параметрах звука Windows"
                                            : L"Записывать с «" + names[i] + L"»",
                           true});
        if (selected)
            Round(item, float(S(8)), kAccentSoft.C());
        else if (hot)
            Round(item, float(S(8)), kSoft.C());
        Rgb fg = selected ? kAccent : kInk;
        Text({item.left + S(10), item.top, item.left + S(34), item.bottom}, i == 0 ? L"" : L"",
             fIconSmall, selected ? kAccent : kMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text({item.left + S(42), item.top, item.right - S(34), item.bottom}, names[i], fBody, fg);
        if (selected)
            Text({item.right - S(32), item.top, item.right - S(8), item.bottom}, L"", fIconSmall, kAccent,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (i == 0 && count > 1)
            Line(float(item.left + S(10)), float(item.bottom + S(2)) - .5f, float(item.right - S(10)),
                 float(item.bottom + S(2)) - .5f, kLine.C());
        y += itemH + (i == 0 ? S(4) : 0);
    }
}
void Spinner(float cx, float cy, float radius, Rgb c)
{
    gp::Pen p(c.C(), float(S(2)));
    p.SetStartCap(gp::LineCapRound);
    p.SetEndCap(gp::LineCapRound);
    g->DrawArc(&p, cx - radius, cy - radius, radius * 2, radius * 2, float(std::fmod(Seconds() * 360, 360)), 270);
}

// ---------- Header ----------
void DrawHeader()
{
    int h = S(64);
    RECT logo = Rc(S(18), S(14), S(36), S(36));
    Round(logo, float(S(9)), kAccent.C());
    Text(logo, L"", fIcon, kCard, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    Text(Rc(S(64), S(12), S(300), S(22)), L"Voice Lab", fHead, kInk);
    std::wstring sub = source;
    if (!audio.samples.empty())
        sub += L"  ·  " + Clock(Duration()) + L"  ·  " + Num(audio.rate / 1000.0, audio.rate % 1000 ? 1 : 0) +
               L" кГц";
    Text(Rc(S(64), S(33), S(360), S(18)), sub, fSmall, kMuted);

    // Transport in the middle
    int cx = clientW / 2;
    RECT rec = Rc(cx - S(164), S(14), S(160), S(36));
    if (recording)
    {
        // Expanding ring behind the record button
        double phase = std::fmod(Seconds(), 1.4) / 1.4;
        RECT ring = rec;
        int grow = int(phase * S(10));
        InflateRect(&ring, grow, grow);
        Round(ring, float((ring.bottom - ring.top) / 2), gp::Color(BYTE((1 - phase) * 70), kRec.r, kRec.g, kRec.b));
    }
    DrawRecordSplit(rec);
    Btn(PLAY, Rc(cx + S(4), S(14), S(124), S(36)), playing && !toneOnly ? L"Стоп" : L"Слушать", Outline,
        !recording && !audio.samples.empty(), playing && !toneOnly ? L"" : L"",
        HasSelection() ? L"Прослушать выделенное (пробел)" : L"Прослушать с курсора (пробел)");

    int x = clientW - S(16);
    struct Item
    {
        int id;
        const wchar_t *text, *icon, *hint;
        bool enabled;
    } items[] = {{HELP, L"", L"", L"Справка (F1)", true},
                 {EXPORT, L"Отчёт", L"", L"Сохранить показатели в CSV", !audio.samples.empty() && !recording && !busy},
                 {SAVE, L"Сохранить", L"", L"Сохранить дорожку в WAV (Ctrl+S)",
                  !audio.samples.empty() && !recording},
                 {OPEN, L"Открыть", L"", L"Открыть WAV (Ctrl+O)", !recording}};
    for (auto &it : items)
    {
        int w = *it.text ? BtnWidth(it.text, true) : S(36);
        x -= w;
        Btn(it.id, Rc(x, S(14), w, S(36)), it.text, Ghost, it.enabled, it.icon, it.hint);
        x -= S(4);
    }
    Line(0, float(h) - 0.5f, float(clientW), float(h) - 0.5f, kLine.C());
}

// ---------- Waveform ----------
void Envelope(const std::vector<double> &s, double i0, double spp, int w, std::vector<float> &lo,
              std::vector<float> &hi)
{
    lo.assign(w, 0);
    hi.assign(w, 0);
    for (int px = 0; px < w; ++px)
    {
        double fa = i0 + px * spp, fb = fa + spp;
        if (fb <= 0 || fa >= double(s.size()))
            continue;
        size_t a = size_t(std::max(0.0, fa)), b = std::min(s.size(), size_t(std::max(0.0, fb)) + 1);
        float mn = 0, mx = 0;
        for (size_t i = a; i < b; ++i)
        {
            mn = std::min(mn, float(s[i]));
            mx = std::max(mx, float(s[i]));
        }
        lo[px] = mn;
        hi[px] = mx;
    }
}
void FillEnvelope(const RECT &r, const std::vector<float> &lo, const std::vector<float> &hi, double gain,
                  gp::Color c)
{
    int w = int(lo.size());
    if (w < 2)
        return;
    float mid = (r.top + r.bottom) / 2.0f, half = (r.bottom - r.top) / 2.0f;
    std::vector<gp::PointF> pts;
    pts.reserve(w * 2);
    for (int px = 0; px < w; ++px)
        pts.emplace_back(float(r.left + px) + 0.5f, mid - std::max(0.6f, float(hi[px] * gain * half)));
    for (int px = w - 1; px >= 0; --px)
        pts.emplace_back(float(r.left + px) + 0.5f, mid - std::min(-0.6f, float(lo[px] * gain * half)));
    gp::SolidBrush b(c);
    g->FillPolygon(&b, pts.data(), int(pts.size()));
}
void DrawSamples(const RECT &r, double i0, double spp, double gain, gp::Color c)
{
    float mid = (r.top + r.bottom) / 2.0f, half = (r.bottom - r.top) / 2.0f;
    long first = std::max(0L, long(std::floor(i0)) - 1);
    long last = std::min(long(audio.samples.size()) - 1, long(std::ceil(i0 + (r.right - r.left) * spp)) + 1);
    if (last <= first)
        return;
    std::vector<gp::PointF> pts;
    for (long i = first; i <= last; ++i)
        pts.emplace_back(float(r.left + (i - i0) / spp), mid - float(audio.samples[i] * gain * half));
    gp::Pen p(c, float(S(1.6)));
    p.SetLineJoin(gp::LineJoinRound);
    g->DrawLines(&p, pts.data(), int(pts.size()));
    if (spp < 0.12)
        for (auto &pt : pts)
            Dot(pt.X, pt.Y, float(S(2.6)), c);
}
double NiceStep(double span, double pixels, double minPixels)
{
    static const double steps[] = {0.0005, 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2,
                                   0.5,    1,     2,     5,     10,   15,   30,   60};
    for (double s : steps)
        if (s / span * pixels >= minPixels)
            return s;
    return 120;
}
std::wstring TimeLabel(double t, double step)
{
    if (step >= 1)
        return t >= 60 ? Clock(t).substr(0, Clock(t).size() - 2) : Num(t, 0) + L" с";
    return Num(t, step >= 0.1 ? 1 : step >= 0.01 ? 2 : 3);
}
void DrawRuler(const RECT &r, double t0, double t1)
{
    double step = NiceStep(t1 - t0, r.right - r.left, S(90));
    for (double t = std::ceil(t0 / step) * step; t <= t1 + 1e-9; t += step)
    {
        float x = float(r.left + (t - t0) / (t1 - t0) * (r.right - r.left));
        Line(x, float(r.top), x, float(r.top + S(4)), kFaint.C());
        if (x + S(4) + TextWidth(TimeLabel(t, step), fSmall) > r.right)
            break;
        Text(Rc(int(x) + S(4), r.top, S(80), r.bottom - r.top), TimeLabel(t, step), fSmall, kMuted);
    }
}
void DrawLiveWave(const RECT &r)
{
    // Rounded bars, 40 ms each, scrolling to the left; older bars fade out.
    const double barTime = 0.04;
    int step = S(5), barW = S(3);
    double now = RecordedTime();
    float mid = (r.top + r.bottom) / 2.0f, half = (r.bottom - r.top) / 2.0f - S(6);
    double offset = std::fmod(now, barTime) / barTime * step;
    int count = (r.right - r.left) / step;
    long newest = long(std::floor(now / barTime));
    for (int k = 0; k <= count; ++k)
    {
        long bar = newest - k;
        if (bar < 0)
            break;
        size_t a = size_t(bar * barTime * kRate), b = std::min(recorded.size(), size_t((bar + 1) * barTime * kRate));
        if (b <= a)
            continue;
        double e = 0;
        for (size_t i = a; i < b; ++i)
            e += recorded[i] * recorded[i];
        double db = 10 * std::log10(std::max(1e-12, e / (b - a)));
        float hgt = float(std::clamp((db + 62) / 58, 0.03, 1.0) * half);
        float x = float(r.right - S(10) - k * step + offset - step);
        if (x < r.left)
            break;
        BYTE alpha = BYTE(std::clamp(255 - k * 160.0 / count, 70.0, 255.0));
        RECT bar_{int(x), int(mid - hgt), int(x) + barW, int(mid + hgt)};
        Round(bar_, barW / 2.0f, gp::Color(alpha, kRec.r, kRec.g, kRec.b));
    }
    // "Now" marker
    float nx = float(r.right - S(8));
    Line(nx, float(r.top + S(6)), nx, float(r.bottom - S(6)), kRec.C(90), float(S(1.5)));
}
void DrawLevel(const RECT &r)
{
    int segments = 18;
    int w = (r.right - r.left - (segments - 1) * S(2)) / segments;
    double fill = std::clamp((levelDb + 60) / 60, 0.0, 1.0) * segments;
    for (int i = 0; i < segments; ++i)
    {
        Rgb c = i >= segments - 2 ? kBad : i >= segments - 5 ? kWarn : kGood;
        RECT s = Rc(r.left + i * (w + S(2)), r.top, w, r.bottom - r.top);
        Round(s, float(S(2)), i < fill ? c.C() : kSoft.C());
    }
}
void DrawWaveCard(const RECT &card)
{
    Card(card);
    int pad = S(16);
    RECT head = {card.left + pad, card.top + S(10), card.right - pad, card.top + S(46)};
    if (recording)
    {
        float pulse = float(0.5 + 0.5 * std::sin(Seconds() * 6));
        Dot(float(head.left + S(6)), (head.top + head.bottom) / 2.0f, float(S(4.5) + pulse * S(1.5)),
            gp::Color(BYTE(160 + 95 * pulse), kRec.r, kRec.g, kRec.b));
        Text({head.left + S(20), head.top, head.left + S(200), head.bottom}, L"Идёт запись", fHead, kRec);
        Text({head.left + S(130), head.top, head.left + S(260), head.bottom}, Clock(RecordedTime()), fHead, kInk);
        Text({head.left + S(220), head.top, head.right - S(260), head.bottom},
             L"до " + Num(kMaxRecord / 60, 0) + L" мин · 16 кГц", fSmall, kMuted);
        DrawLevel({head.right - S(220), head.top + S(13), head.right, head.bottom - S(13)});
    }
    else
    {
        Text({head.left, head.top, head.left + S(110), head.bottom}, L"Дорожка", fHead, kInk);
        std::wstring info;
        if (HasSelection())
            info = L"Выделено " + Num(selStart, 2) + L" – " + Num(selEnd, 2) + L" с  (" +
                   Num(selEnd - selStart, 2) + L" с)";
        else if (!audio.samples.empty())
            info = L"Курсор " + Num(cursorTime, 2) + L" с · выделите участок мышью";
        Text({head.left + S(92), head.top, head.right - S(330), head.bottom}, info, fSmall, kMuted);
        // Right: undo/redo and zoom
        int x = head.right, bh = S(32), by = head.top + S(2);
        bool can = !audio.samples.empty() && !playing;
        x -= S(32);
        Btn(ZOOMFIT, Rc(x, by, S(32), bh), L"", Ghost, can, L"", L"Показать всю дорожку (0 или двойной клик)");
        x -= S(32);
        Btn(ZOOMIN, Rc(x, by, S(32), bh), L"", Ghost, can, L"", L"Приблизить (+ или колесо мыши)");
        double zoom = Duration() > 0 ? Duration() / std::max(1e-9, viewEnd - viewStart) : 1;
        x -= S(52);
        Text(Rc(x, by, S(52), bh), L"×" + Num(zoom, zoom < 10 ? 1 : 0), fSmall, can ? kMuted : kFaint,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x -= S(32);
        Btn(ZOOMOUT, Rc(x, by, S(32), bh), L"", Ghost, can, L"", L"Отдалить (− или колесо мыши)");
        x -= S(18);
        Line(float(x + S(8)), float(by + S(8)), float(x + S(8)), float(by + bh - S(8)), kLine.C());
        x -= S(32);
        Btn(REDO, Rc(x, by, S(32), bh), L"", Ghost, !redoStack.empty() && !playing, L"", L"Вернуть (Ctrl+Y)");
        x -= S(32);
        Btn(UNDO, Rc(x, by, S(32), bh), L"", Ghost, !undoStack.empty() && !playing, L"",
            L"Отменить (Ctrl+Z)");
    }

    overviewRect = {card.left + pad, head.bottom + S(4), card.right - pad, head.bottom + S(34)};
    RECT rulerRect = {card.left + pad, card.bottom - S(28), card.right - pad, card.bottom - S(8)};
    waveRect = {card.left + pad, overviewRect.bottom + S(8), card.right - pad, rulerRect.top - S(2)};

    if (recording)
    {
        RECT live_ = {overviewRect.left, overviewRect.top, waveRect.right, rulerRect.bottom};
        Round(live_, float(S(8)), gp::Color(255, 252, 247, 246));
        DrawLiveWave(live_);
        return;
    }
    if (audio.samples.empty())
    {
        RECT area = {overviewRect.left, overviewRect.top, waveRect.right, rulerRect.bottom};
        Round(area, float(S(8)), kSoft.C());
        int cy = (area.top + area.bottom) / 2;
        Text({area.left, cy - S(52), area.right, cy - S(8)}, L"", fBig, kFaint,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text({area.left, cy - S(4), area.right, cy + S(20)}, L"Нажмите «Запись» или откройте WAV-файл", fBody,
             kMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text({area.left, cy + S(22), area.right, cy + S(42)},
             L"R — запись  ·  пробел — прослушать  ·  колесо мыши — масштаб", fSmall, kFaint,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    double gain = 0.92 / std::max(peakCache, 1e-3), dur = Duration();
    std::vector<float> lo, hi;
    // Overview: whole track and the visible window
    Round(overviewRect, float(S(6)), kSoft.C());
    int ow = overviewRect.right - overviewRect.left;
    Envelope(audio.samples, 0, double(audio.samples.size()) / ow, ow, lo, hi);
    FillEnvelope(overviewRect, lo, hi, gain * 0.9, kFaint.C(200));
    if (HasSelection())
    {
        RECT s = {overviewRect.left + int(selStart / dur * ow), overviewRect.top,
                  overviewRect.left + int(selEnd / dur * ow) + 1, overviewRect.bottom};
        Box(kAccent.C(50), RF(s));
    }
    RECT vis = {overviewRect.left + int(viewStart / dur * ow), overviewRect.top,
                overviewRect.left + std::max(int(viewEnd / dur * ow), int(viewStart / dur * ow) + S(6)),
                overviewRect.bottom};
    Round(vis, float(S(5)), kAccent.C(28), kAccent.C(200), float(S(1.5)));

    // Main wave
    int w = waveRect.right - waveRect.left;
    float mid = (waveRect.top + waveRect.bottom) / 2.0f, half = (waveRect.bottom - waveRect.top) / 2.0f;
    Line(float(waveRect.left), mid, float(waveRect.right), mid, kLine.C());
    for (float k : {-0.5f, 0.5f})
        Line(float(waveRect.left), mid + k * half, float(waveRect.right), mid + k * half, gp::Color(110, 236, 234, 230));
    double i0 = viewStart * audio.rate, spp = (viewEnd - viewStart) * audio.rate / w;
    float sx = XAt(selStart), ex = XAt(selEnd);
    // Selection band limited to the visible part of the wave
    float csx = std::clamp(sx, float(waveRect.left), float(waveRect.right));
    float cex = std::clamp(ex, float(waveRect.left), float(waveRect.right));
    if (HasSelection())
        Box(kAccentSoft.C(), csx, float(waveRect.top), cex - csx, float(waveRect.bottom - waveRect.top));
    auto draw = [&](gp::Color c) {
        if (spp >= 1.2)
        {
            Envelope(audio.samples, i0, spp, w, lo, hi);
            FillEnvelope(waveRect, lo, hi, gain, c);
        }
        else
            DrawSamples(waveRect, i0, spp, gain, c);
    };
    g->SetClip(RF(waveRect));
    draw(HasSelection() ? kAccent.C(110) : kAccent.C());
    if (HasSelection())
    {
        g->SetClip(gp::RectF(csx, float(waveRect.top), cex - csx, float(waveRect.bottom - waveRect.top)));
        draw(kAccent.C());
    }
    g->ResetClip();
    if (HasSelection())
    {
        for (float x : {sx, ex})
            if (x >= waveRect.left - 1 && x <= waveRect.right + 1)
            {
                Line(x, float(waveRect.top), x, float(waveRect.bottom), kAccent.C(), float(S(1.5)));
                Round({int(x) - S(4), waveRect.top - S(3), int(x) + S(4), waveRect.top + S(5)}, float(S(3)),
                      kAccent.C());
            }
    }
    else if (cursorTime > 0)
    {
        float x = XAt(cursorTime);
        if (x >= waveRect.left && x <= waveRect.right)
            Line(x, float(waveRect.top), x, float(waveRect.bottom), kInk.C(160), 1);
    }
    double ph = PlayheadTime();
    if (ph >= 0)
    {
        float x = XAt(ph);
        if (x >= waveRect.left && x <= waveRect.right)
        {
            Line(x, float(waveRect.top), x, float(waveRect.bottom), kInk.C(), float(S(1.5)));
            gp::PointF tri[] = {{x - S(5), float(waveRect.top - S(4))},
                                {x + S(5), float(waveRect.top - S(4))},
                                {x, float(waveRect.top + S(3))}};
            gp::SolidBrush ink(kInk.C());
            g->FillPolygon(&ink, tri, 3);
        }
    }
    if (hoverTime >= 0 && drag == Drag::None && !playing)
    {
        float x = XAt(hoverTime);
        if (x >= waveRect.left && x <= waveRect.right)
            Line(x, float(waveRect.top), x, float(waveRect.bottom), kInk.C(45), 1);
    }
    DrawRuler(rulerRect, viewStart, viewEnd);

    // Floating tools above a selection
    if (HasSelection() && drag == Drag::None && !playing)
    {
        struct Tool
        {
            int id;
            const wchar_t *text, *hint;
        } tools[] = {{CROP, L"Обрезать", L"Оставить только выделенное (Ctrl+T)"},
                     {ERASE, L"Удалить", L"Вырезать выделенное (Delete)"},
                     {SILENCE, L"Тишина", L"Заглушить выделенное"},
                     {FADEIN, L"Появление", L"Плавное нарастание громкости"},
                     {FADEOUT, L"Затухание", L"Плавное затухание громкости"},
                     {NORMALIZE, L"Громкость", L"Сделать выделенное громче до −1 дБ"}};
        int total = S(8);
        for (auto &t : tools)
            total += TextWidth(t.text, fBody) + S(20);
        int center = int((std::clamp(sx, float(waveRect.left), float(waveRect.right)) +
                          std::clamp(ex, float(waveRect.left), float(waveRect.right))) /
                         2);
        int x = std::clamp(center - total / 2, int(waveRect.left) + S(4), int(waveRect.right) - total - S(4));
        RECT pill = Rc(x, waveRect.top + S(8), total, S(34));
        Round({pill.left, pill.top + S(2), pill.right, pill.bottom + S(3)}, float(S(10)), gp::Color(22, 0, 0, 0));
        Round(pill, float(S(10)), kCard.C(), kLine.C());
        x += S(4);
        for (auto &t : tools)
        {
            int bw = TextWidth(t.text, fBody) + S(20);
            Btn(t.id, Rc(x, pill.top + S(3), bw, S(28)), t.text, Ghost, true, nullptr, t.hint);
            x += bw;
        }
    }
}

// ---------- Charts ----------
const std::vector<Point> &ChartData()
{
    return recording ? live : track;
}
float ChartX(double t)
{
    return float(plotArea.left + (t - chartT0) / std::max(1e-9, chartT1 - chartT0) * (plotArea.right - plotArea.left));
}
// Draws a polyline split at gaps; optional translucent area under it.
template <class Get, class Map>
void Series(const RECT &r, Get get, Map map, Rgb color, bool area)
{
    const auto &data = ChartData();
    std::vector<gp::PointF> seg;
    double lastT = -1;
    auto flush = [&]() {
        if (seg.size() >= 2)
        {
            if (area)
            {
                std::vector<gp::PointF> poly = seg;
                poly.emplace_back(seg.back().X, float(r.bottom));
                poly.emplace_back(seg.front().X, float(r.bottom));
                gp::LinearGradientBrush b(gp::PointF(0, float(r.top)), gp::PointF(0, float(r.bottom + 1)), color.C(70),
                                          color.C(8));
                g->FillPolygon(&b, poly.data(), int(poly.size()));
            }
            gp::Pen p(color.C(), float(S(2)));
            p.SetLineJoin(gp::LineJoinRound);
            p.SetStartCap(gp::LineCapRound);
            p.SetEndCap(gp::LineCapRound);
            g->DrawLines(&p, seg.data(), int(seg.size()));
        }
        else if (seg.size() == 1)
            Dot(seg[0].X, seg[0].Y, float(S(1.5)), color.C());
        seg.clear();
    };
    for (auto &p : data)
    {
        if (p.t < chartT0 - 0.05 || p.t > chartT1 + 0.05)
            continue;
        double v = get(p);
        if (!std::isfinite(v) || (lastT >= 0 && p.t - lastT > 0.06))
            flush();
        if (std::isfinite(v))
        {
            seg.emplace_back(ChartX(p.t), float(std::clamp(map(v), double(r.top), double(r.bottom))));
            lastT = p.t;
        }
        else
            lastT = -1;
    }
    flush();
}
const Point *PointAt(double t)
{
    const auto &data = ChartData();
    const Point *best = nullptr;
    for (auto &p : data)
        if (!best || std::abs(p.t - t) < std::abs(best->t - t))
            best = &p;
    return best && std::abs(best->t - t) < 0.05 ? best : nullptr;
}
const voice::Spectrogram *CurrentSpectrogram()
{
    const double windowLength = spectralWindow == 0 ? .005 : .025;
    for (const auto &spectrum : result.spectrograms)
        if (spectrum.window == windowLength) return &spectrum;
    return nullptr;
}
// Perceptually uniform "inferno"-like map: quiet = near-black, loud = pale yellow.
Rgb SpectralColor(double value)
{
    static const Rgb stops[] = {{4, 4, 18},     {31, 12, 72},  {85, 15, 109},  {136, 34, 106}, {186, 54, 85},
                                {227, 89, 51},  {249, 140, 10}, {249, 201, 50}, {252, 255, 164}};
    constexpr int last = int(std::size(stops)) - 1;
    double position = std::clamp(value, 0.0, 1.0) * last;
    int index = std::min(int(position), last - 1);
    double f = position - index;
    auto mix = [&](BYTE a, BYTE b) { return BYTE(std::lround(a + (b - a) * f)); };
    const Rgb &a = stops[index], &b = stops[index + 1];
    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}
gp::Bitmap *SpectralImage(const voice::Spectrogram &spectrum)
{
    auto &cache = spectralImages[spectralWindow];
    if (cache) return cache.get();
    auto bitmap = std::make_unique<gp::Bitmap>(spectrum.columns, spectrum.rows, PixelFormat32bppARGB);
    if (bitmap->GetLastStatus() != gp::Ok) return nullptr;
    gp::BitmapData data{};
    gp::Rect area(0, 0, spectrum.columns, spectrum.rows);
    if (bitmap->LockBits(&area, gp::ImageLockModeWrite, PixelFormat32bppARGB, &data) != gp::Ok) return nullptr;
    for (int y = 0; y < spectrum.rows; ++y)
    {
        auto *pixels = reinterpret_cast<uint32_t *>(static_cast<BYTE *>(data.Scan0) + y * data.Stride);
        for (int x = 0; x < spectrum.columns; ++x)
        {
            double value = spectrum.levels[size_t(spectrum.rows - 1 - y) * spectrum.columns + x] / 255.0;
            Rgb c = SpectralColor(value);
            pixels[x] = (255u << 24) | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
        }
    }
    bitmap->UnlockBits(&data);
    cache = std::move(bitmap);
    return cache.get();
}
void DrawSpectrogram(const RECT &card, const RECT &head)
{
    int x = head.right - S(266);
    Btn(SPECTRUM_5MS, Rc(x, head.top, S(58), S(30)), L"5 мс", Segment, true, nullptr,
        L"Короткое окно: лучше видны быстрые изменения", spectralWindow == 0);
    Btn(SPECTRUM_25MS, Rc(x + S(62), head.top, S(66), S(30)), L"25 мс", Segment, true, nullptr,
        L"Длинное окно: лучше разделяются гармоники", spectralWindow == 1);
    Btn(SPECTRUM_FORMANTS, Rc(x + S(134), head.top, S(132), S(30)), L"Форманты", Segment, true,
        nullptr, L"Показать или скрыть оценки F1–F3 Praat Burg", showFormants);
    plotArea = {card.left + S(70), card.top + S(80), card.right - S(64), card.bottom - S(32)};
    chartT0 = result.begin;
    chartT1 = result.end > result.begin ? result.end : result.begin + 1;
    const auto *spectrum = CurrentSpectrogram();
    if (recording || busy || !spectrum)
    {
        Round(plotArea, float(S(8)), kSoft.C());
        std::wstring text = recording ? L"Спектрограмма появится после остановки записи"
                            : busy ? L"Praat рассчитывает спектрограмму…"
                            : audio.samples.empty() ? L"Откройте WAV или запишите голос"
                            : result.praatAvailable ? (spectralWindow == 1
                                ? L"Для окна 25 мс недостаточно звука. Попробуйте 5 мс."
                                : L"Спектрограмма недоступна для этого участка")
                            : result.praatStatus;
        Text(plotArea, text, fBody, kMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    spectralMaximumFrequency = spectrum->maximumFrequency;
    auto map = [&](double hz) { return plotArea.bottom - hz / spectrum->maximumFrequency * (plotArea.bottom - plotArea.top); };
    std::wstring information = L"0–" + Num(spectrum->maximumFrequency, 0) + L" Гц · 60 дБ от пика";
    if (hoverFrequency >= 0 && hoverTime >= chartT0 && hoverTime <= chartT1)
    {
        int column = int(std::lround((hoverTime - spectrum->firstTime) / spectrum->timeStep));
        int row = int(std::lround((hoverFrequency - spectrum->firstFrequency) / spectrum->frequencyStep));
        information = Num(hoverTime, 2) + L" с · " + Num(hoverFrequency, 0) + L" Гц";
        if (column >= 0 && column < spectrum->columns && row >= 0 && row < spectrum->rows)
        {
            int level = spectrum->levels[size_t(row) * spectrum->columns + column];
            information += level == 0 ? L" · ≤ −60 дБ от пика" : L" · " + Num(-60 + level * 60.0 / 255, 1) + L" дБ от пика";
        }
    }
    Text({head.left, head.bottom + S(5), head.right - S(190), head.bottom + S(29)}, information, fSmall, kMuted);
    // Overlay colours are chosen outside the inferno hues (no cyan/green/pink in it) so they stay visible;
    // the legend uses deeper tones of the same hues so it reads on the white card.
    const Rgb colors[] = {{255, 255, 255}, {90, 220, 255}, {150, 240, 110}, {255, 130, 220}};
    const Rgb legend[] = {kInk, {16, 140, 190}, {52, 150, 40}, {196, 56, 160}};
    for (int index = 0; index < (showFormants ? 4 : 1); ++index)
    {
        int left = head.right - S(186) + index * S(46);
        Dot(float(left + S(3)), float(head.bottom + S(17)), float(S(3.5)), legend[index].C());
        Text(Rc(left + S(10), head.bottom + S(5), S(35), S(24)), L"F" + std::to_wstring(index), fSmall, legend[index]);
    }
    Round(plotArea, float(S(4)), SpectralColor(0).C());
    auto *bitmap = SpectralImage(*spectrum);
    g->SetClip(RF(plotArea));
    if (bitmap)
    {
        float left = ChartX(spectrum->firstTime - spectrum->timeStep / 2);
        float right = ChartX(spectrum->firstTime + (spectrum->columns - .5) * spectrum->timeStep);
        auto interpolation = g->GetInterpolationMode();
        g->SetInterpolationMode(gp::InterpolationModeNearestNeighbor);
        g->DrawImage(bitmap, gp::RectF(left, float(plotArea.top), right - left, float(plotArea.bottom - plotArea.top)));
        g->SetInterpolationMode(interpolation);
    }
    for (int hz = 1000; hz < spectrum->maximumFrequency; hz += 1000)
        Line(float(plotArea.left), float(map(hz)), float(plotArea.right), float(map(hz)), gp::Color(34, 255, 255, 255));
    // Estimates are split at missing frames; never connect across unvoiced gaps.
    for (int index = 0; index < (showFormants ? 4 : 1); ++index)
    {
        std::vector<gp::PointF> segment;
        double last = -1;
        auto flush = [&]() {
            if (segment.size() > 1)
            {
                float width = float(S(index == 0 ? 1.2 : 1.6));
                gp::Pen halo(gp::Color(120, 0, 0, 0), width + float(S(2)));
                halo.SetLineJoin(gp::LineJoinRound);
                g->DrawLines(&halo, segment.data(), int(segment.size()));
                gp::Pen pen(colors[index].C(240), width);
                pen.SetLineJoin(gp::LineJoinRound);
                if (index == 0) pen.SetDashStyle(gp::DashStyleDash);
                g->DrawLines(&pen, segment.data(), int(segment.size()));
            }
            segment.clear();
        };
        for (const auto &frame : result.frames)
        {
            double hz = index == 0 ? frame.hz : frame.formants[index - 1];
            if (frame.hz <= 0 || hz <= 0 || hz > spectrum->maximumFrequency || (last >= 0 && frame.time - last > .03))
                flush();
            if (frame.hz > 0 && hz > 0 && hz <= spectrum->maximumFrequency)
                segment.emplace_back(ChartX(frame.time), float(map(hz)));
            last = frame.time;
        }
        flush();
    }
    for (double t : {hoverTime, PlayheadTime()})
        if (t >= chartT0 && t <= chartT1)
            Line(ChartX(t), float(plotArea.top), ChartX(t), float(plotArea.bottom), gp::Color(200, 255, 255, 255));
    if (hoverFrequency >= 0)
        Line(float(plotArea.left), float(map(hoverFrequency)), float(plotArea.right), float(map(hoverFrequency)),
             gp::Color(120, 255, 255, 255));
    g->ResetClip();
    // Colour bar: level relative to the raster peak
    {
        RECT bar = {plotArea.right + S(10), plotArea.top, plotArea.right + S(20), plotArea.bottom};
        int h = bar.bottom - bar.top;
        for (int y = 0; y < h; ++y)
            Box(SpectralColor(1.0 - double(y) / std::max(1, h - 1)).C(), float(bar.left), float(bar.top + y),
                float(bar.right - bar.left), 1.f);
        Round(bar, 0, gp::Color(0, 0, 0, 0), kLine.C());
        for (int db : {0, -20, -40, -60})
        {
            int y = bar.top + int(std::lround(-db / 60.0 * h));
            Text({bar.right + S(4), y - S(8), card.right - S(4), y + S(8)}, db == 0 ? std::wstring(L"0") : L"−" + std::to_wstring(-db), fSmall, kMuted,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        Text({bar.left - S(6), plotArea.bottom + S(6), card.right - S(4), plotArea.bottom + S(24)}, L"дБ", fSmall,
             kFaint, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    for (int hz = 0; hz <= spectrum->maximumFrequency; hz += 1000)
        Text({card.left + S(12), int(map(hz)) - S(9), plotArea.left - S(8), int(map(hz)) + S(9)},
             hz == 0 ? L"0 Гц" : Num(hz / 1000.0, 0) + L" кГц", fSmall, kMuted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    DrawRuler({plotArea.left, plotArea.bottom + S(6), plotArea.right, plotArea.bottom + S(24)}, chartT0, chartT1);
}
void DrawCharts(const RECT &card)
{
    Card(card);
    chartsRect = card;
    int pad = S(16), gutter = S(54);
    const auto &data = ChartData();
    RECT head = {card.left + pad, card.top + S(10), card.right - pad, card.top + S(40)};
    Btn(VIEW_GRAPHS, Rc(head.left, head.top, S(88), S(30)), L"Графики", Segment, true, nullptr,
        L"Контуры высоты тона, уровня и HNR", !spectralView);
    Btn(VIEW_SPECTROGRAM, Rc(head.left + S(94), head.top, S(152), S(30)), L"Спектрограмма", Segment, true,
        nullptr, L"Частотная структура звука и форманты Praat", spectralView);
    if (spectralView)
    {
        DrawSpectrogram(card, head);
        return;
    }
    std::wstring range;
    if (recording)
        range = L"последние 8 секунд · Praat, с задержкой";
    else if (!track.empty())
        range = (HasSelection() ? L"выделенный участок " : L"вся дорожка ") + Num(result.begin, 2) + L" – " +
                Num(result.end, 2) + L" с";
    Text({head.left + S(260), head.top, head.right - S(25), head.bottom}, range, fSmall, kMuted);
    if (busy)
        Spinner(float(head.right - S(10)), (head.top + head.bottom) / 2.0f, float(S(7)), kAccent);

    if (recording)
    {
        chartT1 = std::max(8.0, RecordedTime());
        chartT0 = chartT1 - 8;
    }
    else if (!track.empty())
    {
        chartT0 = result.begin;
        chartT1 = result.end;
    }
    RECT body = {card.left + pad, head.bottom + S(6), card.right - pad, card.bottom - S(30)};
    plotArea = {body.left + gutter, body.top, body.right, body.bottom};
    if (data.empty() && !recording)
    {
        Round(body, float(S(8)), kSoft.C());
        Text(body, busy ? L"Считаем показатели…" : L"После записи здесь появятся высота тона, громкость и чистота голоса",
             fBody, kMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    int total = body.bottom - body.top, gap = S(10);
    int hp = int((total - 2 * gap) * 0.44), hr = (total - 2 * gap - hp) / 2;
    RECT rows[3] = {{plotArea.left, body.top, body.right, body.top + hp},
                    {plotArea.left, body.top + hp + gap, body.right, body.top + hp + gap + hr},
                    {plotArea.left, body.top + hp + 2 * gap + hr, body.right, body.bottom}};
    for (auto &r : rows)
        Round({body.left, r.top, r.right, r.bottom}, float(S(6)), gp::Color(255, 251, 250, 248));
    double focus = hoverTime >= 0 ? hoverTime : PlayheadTime();
    if (recording)
        focus = data.empty() ? -1 : data.back().t;
    const Point *at = focus >= 0 ? PointAt(focus) : nullptr;
    if (recording && at && at->hz <= 0)
    {
        // During recording show the latest voiced frame in the header.
        for (auto it = data.rbegin(); it != data.rend() && it->t > data.back().t - 0.3; ++it)
            if (it->hz > 0)
            {
                at = &*it;
                break;
            }
    }
    auto label = [&](const RECT &r, const wchar_t *title, const std::wstring &value, Rgb c) {
        Text({r.left + S(10), r.top + S(4), r.left + S(200), r.top + S(22)}, title, fSmall, kMuted);
        if (!value.empty())
            Text({r.right - S(220), r.top + S(4), r.right - S(10), r.top + S(22)}, value, fSmall, c,
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    };

    // 1) Pitch on a logarithmic note grid
    {
        RECT r = rows[0];
        std::vector<double> hz;
        for (auto &p : data)
            if (p.hz > 0)
                hz.push_back(p.hz);
        int lowMidi = 45, highMidi = 60;
        if (!hz.empty())
        {
            lowMidi = voice::Midi(voice::Percentile(hz, 0.02)) - 2;
            highMidi = voice::Midi(voice::Percentile(hz, 0.98)) + 2;
        }
        if (targetMidi >= 0)
        {
            lowMidi = std::min(lowMidi, targetMidi - 2);
            highMidi = std::max(highMidi, targetMidi + 2);
        }
        while (highMidi - lowMidi < 12)
        {
            --lowMidi;
            ++highMidi;
        }
        double lo = std::log2(voice::NoteHz(lowMidi)), hiL = std::log2(voice::NoteHz(highMidi));
        RECT inner = {r.left, r.top + S(24), r.right, r.bottom - S(6)};
        auto map = [&](double v) { return inner.bottom - (std::log2(v) - lo) / (hiL - lo) * (inner.bottom - inner.top); };
        int span = highMidi - lowMidi;
        for (int m = lowMidi; m <= highMidi; ++m)
        {
            int pc = (m % 12 + 12) % 12;
            bool c = pc == 0, natural = pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11;
            double perSemitone = double(inner.bottom - inner.top) / span;
            bool labelIt = c || (perSemitone >= S(15) && natural) ||
                           (perSemitone * 3 >= S(15) && (pc == 4 || pc == 7));
            if (!natural && span > 16)
                continue;
            float y = float(map(voice::NoteHz(m)));
            if (y < inner.top || y > inner.bottom)
                continue;
            Line(float(r.left), y, float(r.right), y, c ? kLine.C() : gp::Color(120, 236, 234, 230));
            if (labelIt)
                Text({body.left, int(y) - S(8), r.left - S(8), int(y) + S(8)}, voice::NoteName(m), fSmall,
                     c ? kInk : kMuted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
        if (targetMidi >= 0)
        {
            float y0 = float(map(voice::NoteHz(targetMidi) * std::pow(2.0, 50 / 1200.0)));
            float y1 = float(map(voice::NoteHz(targetMidi) * std::pow(2.0, -50 / 1200.0)));
            Box(kGood.C(30), float(r.left), y0, float(r.right - r.left), y1 - y0);
        }
        std::wstring value;
        if (at && at->hz > 0)
        {
            int m = voice::Midi(at->hz);
            double cents = voice::CentsFrom(at->hz, m);
            value = voice::NoteName(m) + L"  " + (cents >= 0 ? L"+" : L"") + Num(cents, 0) + L" ц  ·  " +
                    Num(at->hz, 0) + L" Гц";
        }
        label(r, L"Высота тона", value, kPitch);
        g->SetClip(RF(inner));
        Series(inner, [](const Point &p) { return p.hz > 0 ? p.hz : NAN; }, map, kPitch, false);
        g->ResetClip();
    }
    // 2) Loudness
    {
        RECT r = rows[1];
        RECT inner = {r.left, r.top + S(24), r.right, r.bottom - S(4)};
        auto map = [&](double v) { return inner.bottom - (v + 60) / 60 * (inner.bottom - inner.top); };
        bool roomy = inner.bottom - inner.top >= S(90);
        for (int db : {-48, -40, -36, -24, -20, -12})
        {
            if (roomy ? db % 12 != 0 : db % 20 != 0)
                continue;
            float y = float(map(db));
            if (y < inner.top)
                continue;
            Line(float(r.left), y, float(r.right), y, gp::Color(120, 236, 234, 230));
            Text({body.left, int(y) - S(8), r.left - S(8), int(y) + S(8)}, std::to_wstring(db), fSmall, kMuted,
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
        label(r, L"Уровень, dBFS", at ? Num(std::max(-90.0, at->db), 0) + L" dBFS" : L"", kAccent);
        g->SetClip(RF(inner));
        Series(inner, [](const Point &p) { return std::max(-60.0, p.db); }, map, kAccent, true);
        g->ResetClip();
    }
    // 3) Voice clarity (HNR): higher means cleaner, lower means more noise/hoarseness
    {
        RECT r = rows[2];
        RECT inner = {r.left, r.top + S(24), r.right, r.bottom - S(4)};
        auto map = [&](double v) { return inner.bottom - (std::clamp(v, -10.0, 40.0) + 10) / 50 * (inner.bottom - inner.top); };
        struct Band
        {
            double a, b;
            Rgb c;
        } bands[] = {{0, 8, kBad}, {8, 15, kWarn}, {15, 30, kGood}};
        for (auto &b : bands)
        {
            float y0 = float(map(b.b)), y1 = float(map(b.a));
            Box(b.c.C(16), float(r.left), y0, float(r.right - r.left), y1 - y0);
        }
        Text({body.left, int(map(25)) - S(8), r.left - S(8), int(map(25)) + S(8)}, L"чисто", fSmall, kGood,
             DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        Text({body.left, int(map(4)) - S(8), r.left - S(8), int(map(4)) + S(8)}, L"шум", fSmall, kBad,
             DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        std::wstring value;
        if (at && std::isfinite(at->hnr))
            value = (at->hnr >= 15 ? L"чисто · " : at->hnr >= 8 ? L"с шумом · " : L"хрипло · ") + Num(at->hnr, 0) +
                    L" дБ";
        label(r, L"HNR · Praat", value, kGood);
        g->SetClip(RF(inner));
        Series(inner, [](const Point &p) { return p.hnr; }, map, kGood, false);
        g->ResetClip();
    }
    // Shared time axis, hover and playhead
    DrawRuler({plotArea.left, body.bottom + S(6), plotArea.right, body.bottom + S(24)}, chartT0, chartT1);
    for (double t : {hoverTime, PlayheadTime()})
        if (t >= chartT0 && t <= chartT1 && !recording)
        {
            float x = ChartX(t);
            Line(x, float(body.top), x, float(body.bottom), kInk.C(t == hoverTime ? 50 : 200), 1);
        }
}

// ---------- Side panel ----------
struct HelpSpot { RECT r; const voice::MetricHelpInfo *info; };
std::vector<HelpSpot> helpSpots;
int hoverHelp = -1;
int HelpAt(POINT p)
{
    for (size_t i = helpSpots.size(); i > 0; --i)
        if (PtInRect(&helpSpots[i-1].r, p)) return int(i-1);
    return -1;
}
void HelpIcon(int x, int y, const char *key)
{
    const auto *info = voice::FindMetricHelp(key);
    if (!info) return;
    RECT r = Rc(x, y, S(22), S(22));
    helpSpots.push_back({r, info});
    Round(Rc(x+S(2), y+S(2), S(18), S(18)), float(S(9)), kAccentSoft.C());
    Text(r, L"?", fSmall, kAccent, DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}
int Paragraph(const RECT &r, const std::wstring &s, HFONT f, Rgb c);
void DrawMetricHelp()
{
    if (!mouseTracked || GetForegroundWindow() != window || drag != Drag::None || pressId) return;
    POINT p; GetCursorPos(&p); ScreenToClient(window, &p);
    int index = HelpAt(p);
    if (index < 0) return;
    const auto &spot = helpSpots[index];
    int width = std::min(S(370), clientW-S(24));
    RECT measure = Rc(0, 0, width-S(28), 0);
    g->Flush(gp::FlushIntentionSync);
    auto old = SelectObject(dc, fBody);
    DrawTextW(dc, spot.info->text, -1, &measure, DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
    SelectObject(dc, old);
    int height = measure.bottom-measure.top+S(62);
    int x = spot.r.left-width-S(10);
    if (x < S(8)) x = spot.r.right+S(10);
    x = std::clamp(x, S(8), std::max(S(8), clientW-width-S(8)));
    int y = std::clamp(int(spot.r.top), S(8), std::max(S(8), clientH-height-S(8)));
    Round(Rc(x+S(3), y+S(4), width, height), float(S(10)), kInk.C(28));
    Round(Rc(x, y, width, height), float(S(10)), kCard.C());
    Text(Rc(x+S(14), y+S(10), width-S(28), S(26)), spot.info->title, fHead, kAccent);
    Paragraph(Rc(x+S(14), y+S(45), width-S(28), height-S(52)), spot.info->text, fBody, kInk);
}
void Metric(const RECT &r, const std::wstring &label, const std::wstring &value, const std::wstring &sub,
            Rgb dot = kFaint, bool useDot = false)
{
    Round(r, float(S(9)), kSoft.C());
    int x = r.left + S(12);
    if (useDot)
    {
        Dot(float(x + S(4)), float(r.top + S(17)), float(S(4)), dot.C());
        x += S(14);
    }
    Text({x, r.top + S(8), r.right - S(30), r.top + S(26)}, label, fSmall, kMuted);
    Text({r.left + S(12), r.top + S(26), r.right - S(8), r.top + S(54)}, value, fHead, kInk);
    Text({r.left + S(12), r.top + S(53), r.right - S(8), r.bottom - S(6)}, sub, fSmall, kMuted,
         DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
}
void Grid(const RECT &area, int columns, int rowH, int index, RECT &out)
{
    int gap = S(8), w = (area.right - area.left - gap * (columns - 1)) / columns;
    int c = index % columns, r = index / columns;
    out = Rc(area.left + c * (w + gap), area.top + r * (rowH + gap), w, rowH);
}
int Paragraph(const RECT &r, const std::wstring &s, HFONT f, Rgb c)
{
    RECT m = r;
    g->Flush(gp::FlushIntentionSync);
    auto old = SelectObject(dc, f);
    DrawTextW(dc, s.c_str(), -1, &m, DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    SelectObject(dc, old);
    Text(r, s, f, c, DT_LEFT | DT_TOP | DT_WORDBREAK);
    return m.bottom - m.top;
}
Rgb ScoreColor(double s)
{
    return s >= 75 ? kGood : s >= 50 ? kWarn : kBad;
}
// Live note while recording: median of the last voiced frames
bool LiveNote(double &hz)
{
    std::vector<double> v;
    for (auto it = live.rbegin(); it != live.rend() && v.size() < 5 && it->t > live.back().t - 0.25; ++it)
        if (it->hz > 0)
            v.push_back(it->hz);
    if (v.empty())
        return false;
    hz = voice::Percentile(v, 0.5);
    return true;
}
double LiveInTune()
{
    int good = 0, all = 0;
    for (auto &p : live)
        if (p.hz > 0)
        {
            ++all;
            double c = targetMidi >= 0 ? voice::CentsFrom(p.hz, targetMidi) : voice::CentsFrom(p.hz, voice::Midi(p.hz));
            good += std::abs(c) <= (targetMidi >= 0 ? 50 : 25);
        }
    return all ? 100.0 * good / all : -1;
}
void Gauge(float cx, float cy, float radius, double cents, bool has)
{
    const float a0 = 205, sweep = 130;
    gp::Pen base(kLine.C(), float(S(6)));
    base.SetStartCap(gp::LineCapRound);
    base.SetEndCap(gp::LineCapRound);
    g->DrawArc(&base, cx - radius, cy - radius, radius * 2, radius * 2, a0, sweep);
    gp::Pen zone(kGood.C(), float(S(6)));
    g->DrawArc(&zone, cx - radius, cy - radius, radius * 2, radius * 2, a0 + sweep / 2 - sweep * 0.1f, sweep * 0.2f);
    for (int c = -50; c <= 50; c += 10)
    {
        double a = (a0 + (c + 50) / 100.0 * sweep) * 3.14159265358979 / 180;
        float r1 = radius - S(c % 50 == 0 || c == 0 ? 18 : 12), r2 = radius - S(8);
        Line(cx + float(std::cos(a)) * r1, cy + float(std::sin(a)) * r1, cx + float(std::cos(a)) * r2,
             cy + float(std::sin(a)) * r2, kFaint.C(), float(S(1.5)));
    }
    Text({int(cx - radius) - S(10), int(cy) - S(6), int(cx - radius) + S(60), int(cy) + S(14)}, L"ниже", fSmall,
         kMuted);
    Text({int(cx + radius) - S(60), int(cy) - S(6), int(cx + radius) + S(10), int(cy) + S(14)}, L"выше", fSmall,
         kMuted, DT_RIGHT | DT_SINGLELINE);
    if (!has)
        return;
    double c = std::clamp(cents, -50.0, 50.0);
    double a = (a0 + (c + 50) / 100.0 * sweep) * 3.14159265358979 / 180;
    Rgb col = std::abs(cents) <= 10 ? kGood : std::abs(cents) <= 25 ? kWarn : kBad;
    Line(cx, cy, cx + float(std::cos(a)) * (radius - S(14)), cy + float(std::sin(a)) * (radius - S(14)), col.C(),
         float(S(3)));
    Dot(cx, cy, float(S(6)), col.C());
}
#include "unified_panel.h"

void DrawStatus()
{
    int h = S(30);
    RECT bar = {0, clientH - h, clientW, clientH};
    Line(0, float(bar.top) + 0.5f, float(clientW), float(bar.top) + 0.5f, kLine.C());
    std::wstring hint;
    for (auto &b : buttons)
        if (b.id == hoverId)
            hint = b.hint;
    if (hint.empty())
        hint = L"Колесо — масштаб · Shift+колесо или правая кнопка — прокрутка · двойной клик — приблизить выделенное";
    Text({S(18), bar.top, clientW / 2, bar.bottom}, status, fSmall, kMuted);
    Text({clientW / 2, bar.top, clientW - S(18), bar.bottom}, hint, fSmall, kFaint,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}
void Paint(HDC target)
{
    dc = target;
    gp::Graphics graphics(target);
    graphics.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(gp::PixelOffsetModeHighQuality);
    g = &graphics;
    buttons.clear();
    helpSpots.clear();
    g->Clear(kBg.C());
    DrawHeader();
    int top = S(64) + S(14), bottom = clientH - S(30) - S(14), side = S(440), m = S(16);
    RECT sideCard = {clientW - m - side, top, clientW - m, bottom};
    int left = m, right = sideCard.left - S(14);
    int waveH = std::max(S(270), int((bottom - top) * 0.44));
    DrawWaveCard({left, top, right, top + waveH});
    DrawCharts({left, top + waveH + S(14), right, bottom});
    DrawSide(sideCard);
    DrawMicMenu();
    DrawStatus();
    DrawMetricHelp();
    g->Flush(gp::FlushIntentionSync);
    g = nullptr;
}

// ---------- Report ----------
void Export()
{
    if (busy || recording) return;
    auto p = Choose(true, L"Отчёт CSV (*.csv)\0*.csv\0\0", L"csv");
    if (p.empty())
        return;
    std::ofstream f(std::filesystem::path(p), std::ios::binary);
    f << "\xEF\xBB\xBFпоказатель;значение;единица\n";
    auto emit = [&](const char *key, double v, const char *unit, bool available = true) {
        f << key << ';';
        if (available && std::isfinite(v) && (v >= 0 || std::string(unit) == "dBFS" || std::string(unit) == "dB"))
            f << v;
        f << ';' << unit << '\n';
    };
    auto text = [&](const char *key, const std::wstring &value) {
        std::wstring escaped;
        for (wchar_t c : value)
        {
            if (c == L'"')
                escaped += L'"';
            escaped += c == L'\n' ? L' ' : c;
        }
        f << key << ";\"" << Narrow(escaped) << "\";text\n";
    };
    emit("Начало участка", result.begin, "s");
    emit("Конец участка", result.end, "s");
    text("Средняя нота", daily.tone ? voice::NoteName(daily.noteMidi) : L"");
    emit("Средний тон", result.mean > 0 ? result.mean : -1, "Hz");
    emit("Минимум тона", result.mean > 0 ? result.minimum : -1, "Hz");
    emit("Максимум тона", result.mean > 0 ? result.maximum : -1, "Hz");
    text("Регистр", daily.registerName);
    emit("Диапазон", daily.rangeSemitones, "semitones");
    emit("Разброс тона", voice::SpreadCents(result), "cents");
    emit("Акустический индекс (эвристика)", daily.clarityScore, "0..100");
    if (result.hasHnr)
        emit("HNR", result.hnrDb, "dB");
    emit("Jitter", result.jitter, "percent");
    emit("Shimmer", result.shimmer, "percent");
    text("Analysis_engine", result.praatAvailable ? L"Praat " + Widen(result.praatVersion) + L" / " + Widen(result.praatEngine) : result.praatStatus);
    for (const auto &info : voice::PraatMetrics)
    {
        const auto *metric = result.Metric(info.key);
        f << "Praat_" << info.key << ';';
        if (metric && metric->available) f << metric->value;
        f << ';' << info.unit << '\n';
    }
    std::wstring unavailable;
    for (const auto &key : result.unavailableAnalyses) unavailable += Widen(key) + L" ";
    text("Unavailable_analyses", unavailable);
    text("Tempo_method", L"Estimate from Praat Intensity peaks; not syllable recognition");
    text("Spectrogram_display", L"Native Praat Gaussian power; -60..0 dB relative to each raster peak; 8-bit display only");
    for (const auto &spectrum : result.spectrograms)
    {
        std::string key = spectrum.window == .005 ? "Spectrogram_5ms_grid" : "Spectrogram_25ms_grid";
        text(key.c_str(), std::to_wstring(spectrum.columns) + L" x " + std::to_wstring(spectrum.rows) +
             L"; dt=" + Num(spectrum.timeStep, 6) + L" s; df=" + Num(spectrum.frequencyStep, 6) + L" Hz");
    }
    emit("GNE", result.gne, "0..1");
    emit("Непрерывный звук", daily.phonation, "s");
    emit("Попадание в ноту", daily.inTune, "percent");
    emit("Громкость", daily.loudness, "dBFS");
    emit("Паузы", daily.pauses, "percent");
    emit("Темп", daily.syllableRate, "syllables/s");
    emit("Выразительность", daily.expressiveness, "semitones");
    emit("Перегрузка", result.clipped, "percent");
    text("Задача", goal == voice::Goal::Steady ? L"Ровный звук" : goal == voice::Goal::Speech ? L"Речь" : L"Обзор");
    text("Вывод", coaching.title + L". " + coaching.explanation);
    emit("Headroom", coaching.headroom, "dB", coaching.hasLevel);
    emit("Gain_to_peak_minus3", coaching.gainToMinus3, "dB", coaching.hasLevel && result.clipped < .1);
    if (reference) { text("Образец", referenceTitle); text("Сравнение", referenceComparison); }
    f << "\ntime_s;F0_Hz;level_dBFS;HNR_dB;intensity_dB_uncalibrated;F1_Hz;F2_Hz;F3_Hz;pitch_strength\n";
    for (const auto &frame : result.frames)
    {
        f << frame.time << ';';
        if (frame.hz > 0) f << frame.hz;
        f << ';' << frame.db << ';';
        if (frame.hasHnr) f << frame.hnrDb;
        f << ';';
        if (frame.hasIntensity) f << frame.intensityDb;
        for (double formant : frame.formants) { f << ';'; if (formant > 0) f << formant; }
        f << ';' << frame.confidence;
        f << '\n';
    }
    if (!f)
        Error(L"Не удалось сохранить отчёт");
    else
        status = L"Отчёт сохранён";
    Refresh();
}

// ---------- Commands ----------
void Run(int id)
{
    try
    {
        if (id >= DETAIL_BASE && id < DETAIL_BASE + 6)
        {
            panelDetails[id - DETAIL_BASE] = !panelDetails[id - DETAIL_BASE];
            Refresh();
            return;
        }
        if (id >= MIC_BASE && id <= MIC_BASE + int(micDevices.size()))
        {
            int index = id - MIC_BASE;
            micName = index == 0 ? L"" : micDevices[index - 1].name;
            micMenuOpen = false;
            SaveMicSetting();
            status = L"Устройство ввода: " + MicLabel();
            Refresh();
            return;
        }
        if (id == MIC_MENU)
        {
            micMenuOpen = !micMenuOpen && !recording;
            if (micMenuOpen)
                EnumerateMics();
            Refresh();
            return;
        }
        if (id >= JUMP_BASE && id < JUMP_BASE + 6)
        {
            panelScroll = std::clamp(panelAnchors[id - JUMP_BASE], 0, panelScrollMax);
            Refresh();
            return;
        }
        switch (id)
        {
        case OPEN: {
            if (recording)
                return;
            auto p = Choose(false, L"Звуковые файлы WAV (*.wav)\0*.wav\0\0", L"wav");
            if (p.empty())
                return;
            auto loaded = voice::LoadWave(p);
            if (playing)
                StopPlayback();
            if (!audio.samples.empty())
            {
                undoStack.push_back(audio);
                redoStack.clear();
            }
            audio = std::move(loaded);
            source = std::filesystem::path(p).filename().wstring();
            selStart = selEnd = cursorTime = 0;
            status = L"Файл открыт. Выделите участок мышью, колесом мыши приблизьте волну.";
            AudioChanged(true);
            break;
        }
        case RECORD:
            Record();
            break;
        case PLAY:
            Play();
            break;
        case SAVE: {
            if (audio.samples.empty())
                return;
            auto p = Choose(true, L"WAV PCM 16 бит (*.wav)\0*.wav\0\0", L"wav");
            if (!p.empty())
            {
                voice::SaveWave(audio, p);
                source = std::filesystem::path(p).filename().wstring();
                status = L"Дорожка сохранена в WAV";
            }
            break;
        }
        case EXPORT:
            if (!audio.samples.empty())
                Export();
            break;
        case CROP:
        case ERASE:
        case SILENCE:
        case FADEIN:
        case FADEOUT:
        case NORMALIZE:
            Edit(id);
            break;
        case UNDO:
        case REDO:
            UndoRedo(id == UNDO);
            break;
        case ZOOMIN:
        case ZOOMOUT: {
            double c = HasSelection() ? (selStart + selEnd) / 2 : (goalStart + goalEnd) / 2;
            ZoomAt(c, id == ZOOMIN ? 0.5 : 2);
            break;
        }
        case ZOOMFIT:
            FitView();
            break;
        case GOAL_OVERVIEW:
        case GOAL_STEADY:
        case GOAL_SPEECH:
            goal = voice::Goal(id - GOAL_OVERVIEW);
            panelScroll = 0;
            UpdateCoaching();
            break;
        case FIND_STEADY:
            if (!busy && !recording && coaching.segment.available)
            {
                selStart = coaching.segment.begin;
                selEnd = coaching.segment.end;
                cursorTime = selStart;
                SetView(std::max(0.0, selStart-.1), std::min(Duration(), selEnd+.1), false);
                status = L"Выбран наиболее ровный участок: пересчитываем Praat";
                Analyze();
                panelScroll = 0;
            }
            break;
        case NORMALIZE_PEAK:
            if (!busy && !recording && coaching.canNormalize) Edit(NORMALIZE_PEAK);
            break;
        case REMEMBER_REFERENCE:
            if (!busy && !recording && result.praatAvailable && daily.tone && result.clipped < .1 && result.end-result.begin >= 1)
            {
                reference = std::make_unique<voice::Result>(result);
                reference->spectrograms.clear();
                referenceGoal = goal;
                referenceTitle = source + L" · " + Num(result.end-result.begin, 2) + L" с";
                UpdateCoaching();
                status = L"Образец сохранён. Запишите или откройте следующую попытку для сравнения";
            }
            break;
        case VIEW_GRAPHS:
        case VIEW_SPECTROGRAM:
            spectralView = id == VIEW_SPECTROGRAM;
            hoverFrequency = -1;
            break;
        case SPECTRUM_5MS:
        case SPECTRUM_25MS:
            spectralWindow = id == SPECTRUM_5MS ? 0 : 1;
            break;
        case SPECTRUM_FORMANTS:
            showFormants = !showFormants;
            break;
        case NOTE_PREV:
        case NOTE_NEXT:
            if (targetMidi < 0)
                targetMidi = daily.tone ? daily.noteMidi : 57;
            else
                targetMidi = std::clamp(targetMidi + (id == NOTE_NEXT ? 1 : -1), 28, 88);
            daily = voice::Daily(result, targetMidi);
            break;
        case NOTE_AUTO:
            targetMidi = -1;
            daily = voice::Daily(result, targetMidi);
            break;
        case NOTE_PLAY:
            PlayNote(targetMidi >= 0 ? targetMidi : daily.tone ? daily.noteMidi : 57);
            break;
        case DIARY:
            AddDiary();
            break;
        case HELP:
            MessageBoxW(
                window,
                L"Запись и файлы\n"
                L"• «Запись» (R) — запись с микрофона до 2 минут; графики обновляются во время записи.\n"
                L"• «Открыть» — WAV PCM/Float до 120 с. «Сохранить» — вся дорожка в WAV.\n\n"
                L"Спектрограмма Praat\n"
                L"• Над графиками выберите «Спектрограмма»: окно 5 мс — быстрые изменения, 25 мс — гармоники.\n"
                L"• «Форманты» включает оценки F1–F3. Наведение показывает время, частоту и уровень от пика.\n\n"
                L"Волна\n"
                L"• Колесо мыши — приблизить/отдалить к курсору; Shift+колесо или правая кнопка — прокрутка.\n"
                L"• Протяните мышью — выделить участок; края выделения можно двигать.\n"
                L"• Двойной клик — приблизить выделенное; 0 — показать всю дорожку.\n"
                L"• Над выделением: Обрезать (Ctrl+T), Удалить (Delete), Тишина, Появление, Затухание, "
                L"Громкость. Ctrl+Z / Ctrl+Y — отменить / вернуть.\n\n"
                L"Общая панель «Разбор записи»\n"
                L"• Прокрутите вниз: запись, высота, периодичность, тембр, речь и история. «Все числа» раскрывает параметры.\n"
                L"• Выберите задачу: обзор, ровный звук или речь. Кнопки разделов быстро переходят к нужному месту.\n"
                L"• «Найти ровный участок» выделяет фрагмент по контурам Praat. «Пик −3 dBFS» меняет уровень; Ctrl+Z отменяет.\n"
                L"• Сохраните попытку как образец и запишите следующую: появится сравнение измерений.\n"
                L"• Тюнер находится в разделе высоты: выберите ноту, прослушайте и спойте.\n\n"
                L"Индекс и подсказки — правила приложения, а не медицинская оценка. Сравнивайте одинаковые звуки: микрофон, "
                L"расстояние и тишина.",
                L"Как пользоваться Voice Lab", MB_OK | MB_ICONINFORMATION);
            break;
        }
    }
    catch (const std::exception &e)
    {
        Error(L"Не удалось выполнить операцию.\n\n" + Widen(e.what()));
    }
    Refresh();
}

// ---------- Mouse ----------
const Button *ButtonAt(POINT p)
{
    for (auto it = buttons.rbegin(); it != buttons.rend(); ++it)
        if (PtInRect(&it->r, p))
            return &*it;
    return nullptr;
}
bool CanTouchWave()
{
    return !recording && !audio.samples.empty();
}
void UpdateHover(POINT p)
{
    int help = HelpAt(p);
    auto b = ButtonAt(p);
    int id = b && b->enabled ? b->id : 0;
    double t = -1;
    if (CanTouchWave() && PtInRect(&waveRect, p))
        t = TimeAt(p.x);
    else if (!recording && !track.empty() && p.x >= plotArea.left && p.x <= plotArea.right && p.y >= plotArea.top &&
             p.y <= plotArea.bottom)
        t = chartT0 + double(p.x - plotArea.left) / std::max<LONG>(1, plotArea.right - plotArea.left) *
                          (chartT1 - chartT0);
    if (b)
        t = -1;
    double frequency = spectralView && !recording && !busy && !b && PtInRect(&plotArea, p)
        ? std::clamp(double(plotArea.bottom - p.y) / std::max<LONG>(1, plotArea.bottom - plotArea.top) * spectralMaximumFrequency,
                     0.0, spectralMaximumFrequency) : -1;
    if (help != hoverHelp || id != hoverId || t != hoverTime || frequency != hoverFrequency)
    {
        hoverHelp = help;
        hoverId = id;
        hoverTime = t;
        hoverFrequency = frequency;
        Refresh();
    }
}
void OnLeftDown(POINT p, bool dbl)
{
    if (micMenuOpen)
    {
        // While the menu is open, a click elsewhere only closes it.
        auto b = ButtonAt(p);
        bool inside = b && (b->id == MIC_MENU || b->id == MIC_PANEL || b->id >= MIC_BASE);
        if (!inside)
        {
            micMenuOpen = false;
            Refresh();
            return;
        }
    }
    if (HelpAt(p) >= 0) { Refresh(); return; }
    if (auto b = ButtonAt(p))
    {
        if (b->enabled)
        {
            pressId = b->id;
            SetCapture(window);
            Refresh();
        }
        return;
    }
    if (!CanTouchWave() || playing)
        return;
    if (PtInRect(&overviewRect, p))
    {
        drag = Drag::Overview;
        SetCapture(window);
        double t = double(p.x - overviewRect.left) / (overviewRect.right - overviewRect.left) * Duration();
        double span = goalEnd - goalStart;
        SetView(t - span / 2, t + span / 2);
        return;
    }
    if (!PtInRect(&waveRect, p))
        return;
    if (dbl)
    {
        if (HasSelection())
        {
            double pad = (selEnd - selStart) * 0.08;
            SetView(selStart - pad, selEnd + pad);
        }
        else
            FitView();
        return;
    }
    dragPoint = p;
    float sx = XAt(selStart), ex = XAt(selEnd);
    if (HasSelection() && std::abs(p.x - sx) <= S(6))
        drag = Drag::EdgeLeft;
    else if (HasSelection() && std::abs(p.x - ex) <= S(6))
        drag = Drag::EdgeRight;
    else
    {
        drag = Drag::Select;
        anchor = std::clamp(TimeAt(p.x), 0.0, Duration());
    }
    SetCapture(window);
}
void OnMove(POINT p)
{
    double dur = Duration();
    switch (drag)
    {
    case Drag::None:
        UpdateHover(p);
        return;
    case Drag::Overview: {
        double t = double(p.x - overviewRect.left) / (overviewRect.right - overviewRect.left) * dur;
        double span = goalEnd - goalStart;
        SetView(t - span / 2, t + span / 2, false);
        break;
    }
    case Drag::Pan: {
        double span = viewEnd - viewStart;
        double shift = double(dragPoint.x - p.x) / (waveRect.right - waveRect.left) * span;
        SetView(dragViewStart + shift, dragViewStart + shift + span, false);
        break;
    }
    case Drag::Select: {
        if (std::abs(p.x - dragPoint.x) < S(3))
            return;
        double t = std::clamp(TimeAt(p.x), 0.0, dur);
        selStart = std::min(anchor, t);
        selEnd = std::max(anchor, t);
        break;
    }
    case Drag::EdgeLeft:
    case Drag::EdgeRight: {
        double t = std::clamp(TimeAt(p.x), 0.0, dur);
        double &edge = drag == Drag::EdgeLeft ? selStart : selEnd;
        edge = t;
        if (selStart > selEnd)
        {
            std::swap(selStart, selEnd);
            drag = drag == Drag::EdgeLeft ? Drag::EdgeRight : Drag::EdgeLeft;
        }
        break;
    }
    }
    // Keep the hover readout in sync while dragging
    hoverTime = PtInRect(&waveRect, p) ? TimeAt(p.x) : -1;
    Refresh();
}
void OnLeftUp(POINT p)
{
    if (pressId)
    {
        int id = pressId;
        pressId = 0;
        ReleaseCapture();
        auto b = ButtonAt(p);
        if (b && b->id == id && b->enabled)
            Run(id);
        Refresh();
        return;
    }
    Drag was = drag;
    drag = Drag::None;
    ReleaseCapture();
    if (was == Drag::Select)
    {
        if (std::abs(p.x - dragPoint.x) < S(3))
        {
            bool had = HasSelection();
            selStart = selEnd = 0;
            cursorTime = anchor;
            status = L"Курсор " + Num(cursorTime, 2) + L" с. Протяните мышью, чтобы выделить участок.";
            if (had)
                Analyze();
        }
        else
        {
            status = L"Выделено " + Num(selEnd - selStart, 2) + L" с — показатели пересчитываются для участка";
            Analyze();
        }
    }
    else if (was == Drag::EdgeLeft || was == Drag::EdgeRight)
    {
        if (!HasSelection())
            selStart = selEnd = 0;
        Analyze();
    }
    Refresh();
}

// ---------- Window ----------
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        window = hWnd;
        return 0;
    case WM_GETMINMAXINFO: {
        auto p = (MINMAXINFO *)lp;
        p->ptMinTrackSize = {S(1180), S(780)};
        return 0;
    }
    case WM_SIZE: {
        RECT rect;
        GetClientRect(window, &rect);
        clientW = std::max<LONG>(1, rect.right);
        clientH = std::max<LONG>(1, rect.bottom);
        Refresh();
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(hWnd, &ps), mem = CreateCompatibleDC(screen);
        HBITMAP bmp = CreateCompatibleBitmap(screen, clientW, clientH);
        auto old = SelectObject(mem, bmp);
        Paint(mem);
        BitBlt(screen, 0, 0, clientW, clientH, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetFocus(hWnd);
        OnLeftDown({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}, msg == WM_LBUTTONDBLCLK);
        return 0;
    case WM_MOUSEMOVE: {
        if (!mouseTracked)
        {
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, hWnd, 0};
            TrackMouseEvent(&t);
            mouseTracked = true;
        }
        OnMove({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        return 0;
    }
    case WM_MOUSELEAVE:
        mouseTracked = false;
        hoverHelp = -1;
        if (drag == Drag::None && !pressId)
        {
            hoverId = 0;
            hoverTime = -1;
            hoverFrequency = -1;
            Refresh();
        }
        return 0;
    case WM_LBUTTONUP:
        OnLeftUp({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        return 0;
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (CanTouchWave() && PtInRect(&waveRect, p) && drag == Drag::None)
        {
            drag = Drag::Pan;
            dragPoint = p;
            dragViewStart = viewStart;
            SetCapture(hWnd);
        }
        return 0;
    }
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
        if (drag == Drag::Pan)
        {
            drag = Drag::None;
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (drag != Drag::None && (HWND)lp != hWnd)
        {
            bool reanalyze = drag == Drag::Select || drag == Drag::EdgeLeft || drag == Drag::EdgeRight;
            drag = Drag::None;
            if (reanalyze)
                Analyze();
        }
        pressId = 0;
        return 0;
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hWnd, &p);
        if (PtInRect(&panelBody, p))
        {
            panelScroll = std::clamp(panelScroll - int(GET_WHEEL_DELTA_WPARAM(wp) / double(WHEEL_DELTA) * S(144)),
                                     0, panelScrollMax);
            Refresh();
            return 0;
        }
        if (!CanTouchWave() || !(PtInRect(&waveRect, p) || PtInRect(&overviewRect, p)))
            return 0;
        double notches = GET_WHEEL_DELTA_WPARAM(wp) / double(WHEEL_DELTA);
        if (msg == WM_MOUSEHWHEEL || (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT))
            Pan((msg == WM_MOUSEHWHEEL ? 0.15 : -0.15) * notches);
        else
            ZoomAt(PtInRect(&waveRect, p) ? std::clamp(TimeAt(p.x), 0.0, Duration()) : (goalStart + goalEnd) / 2,
                   std::pow(0.8, notches));
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT)
        {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(hWnd, &p);
            LPCWSTR cursor = IDC_ARROW;
            auto b = ButtonAt(p);
            if (HelpAt(p) >= 0)
                cursor = IDC_HELP;
            else if (b && b->enabled)
                cursor = IDC_HAND;
            else if (drag == Drag::Pan)
                cursor = IDC_SIZEALL;
            else if (!b && CanTouchWave() && !playing && PtInRect(&waveRect, p))
            {
                bool edge = HasSelection() &&
                            (std::abs(p.x - XAt(selStart)) <= S(6) || std::abs(p.x - XAt(selEnd)) <= S(6));
                cursor = edge || drag == Drag::EdgeLeft || drag == Drag::EdgeRight ? IDC_SIZEWE : IDC_IBEAM;
            }
            else if (!b && CanTouchWave() && PtInRect(&overviewRect, p))
                cursor = IDC_HAND;
            SetCursor(LoadCursor(nullptr, cursor));
            return TRUE;
        }
        break;
    case WM_KEYDOWN: {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        switch (wp)
        {
        case VK_SPACE:
            if (recording)
                Run(RECORD);
            else
                Run(PLAY);
            break;
        case 'R':
            if (!ctrl)
                Run(RECORD);
            break;
        case 'O':
            if (ctrl)
                Run(OPEN);
            break;
        case 'S':
            if (ctrl)
                Run(SAVE);
            break;
        case 'Z':
            if (ctrl)
                Run(GetKeyState(VK_SHIFT) < 0 ? REDO : UNDO);
            break;
        case 'Y':
            if (ctrl)
                Run(REDO);
            break;
        case 'T':
            if (ctrl)
                Run(CROP);
            break;
        case 'A':
            if (ctrl && !audio.samples.empty() && !recording)
            {
                selStart = 0;
                selEnd = Duration();
                Analyze();
                Refresh();
            }
            break;
        case VK_DELETE:
        case VK_BACK:
            Run(ERASE);
            break;
        case VK_ESCAPE:
            if (micMenuOpen)
            {
                micMenuOpen = false;
                Refresh();
            }
            else if (HasSelection())
            {
                selStart = selEnd = 0;
                Analyze();
                Refresh();
            }
            break;
        case VK_ADD:
        case VK_OEM_PLUS:
            Run(ZOOMIN);
            break;
        case VK_SUBTRACT:
        case VK_OEM_MINUS:
            Run(ZOOMOUT);
            break;
        case '0':
        case VK_NUMPAD0:
            Run(ZOOMFIT);
            break;
        case VK_LEFT:
        case VK_RIGHT:
            if (CanTouchWave())
                Pan(wp == VK_LEFT ? -0.2 : 0.2);
            break;
        case VK_F1:
            Run(HELP);
            break;
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == ANIMATION)
        {
            if (zooming)
            {
                double k = 0.28;
                viewStart += (goalStart - viewStart) * k;
                viewEnd += (goalEnd - viewEnd) * k;
                double span = goalEnd - goalStart;
                if (std::abs(viewStart - goalStart) < span * 1e-3 && std::abs(viewEnd - goalEnd) < span * 1e-3)
                {
                    viewStart = goalStart;
                    viewEnd = goalEnd;
                    zooming = false;
                }
            }
            if (recording && RecordedTime() >= kMaxRecord)
                StopRecording();
            UpdateTimer();
            Refresh();
        }
        return 0;
    case MM_WIM_DATA:
        if (input && (HWAVEIN)wp == input && recording)
        {
            auto h = reinterpret_cast<WAVEHDR *>(lp);
            Consume(*h);
            waveInAddBuffer(input, h, sizeof(WAVEHDR));
            nextBuffer = int(h - inHeaders.data() + 1) % kBuffers;
        }
        return 0;
    case MM_WOM_DONE:
        if (output && (HWAVEOUT)wp == output && playing)
            StopPlayback();
        return 0;
    case ANALYZED:
        if (worker)
        {
            WaitForSingleObject(worker, INFINITE);
            CloseHandle(worker);
            worker = nullptr;
        }
        busy = false;
        if (pendingAnalysis)
        {
            pendingAnalysis = false;
            job.reset();
            Analyze();
            return 0;
        }
        if (job)
        {
            result = std::move(job->output);
            if (!job->error.empty())
                status = job->error;
            job.reset();
            BuildTrack();
        }
        UpdateTimer();
        Refresh();
        return 0;
    case WM_CLOSE:
        cancel = true;
        if (worker)
        {
            WaitForSingleObject(worker, INFINITE);
            CloseHandle(worker);
            worker = nullptr;
        }
        CloseInput();
        StopPlayback();
        DestroyWindow(hWnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}
HFONT MakeFont(int px, int weight, const wchar_t *face = L"Segoe UI")
{
    return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
}
int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR command, int nCmdShow)
{
    instance = hInstance;
    SetProcessDPIAware();
    HDC screen = GetDC(nullptr);
    dpi = GetDeviceCaps(screen, LOGPIXELSX) / 96.0;
    ReleaseDC(nullptr, screen);
    gp::GdiplusStartupInput startup;
    ULONG_PTR token = 0;
    if (gp::GdiplusStartup(&token, &startup, nullptr) != gp::Ok)
        return 4;
    fTitle = MakeFont(20, FW_SEMIBOLD);
    fHead = MakeFont(16, FW_SEMIBOLD);
    fBody = MakeFont(14, FW_NORMAL);
    fSmall = MakeFont(12, FW_NORMAL);
    fBig = MakeFont(34, FW_SEMIBOLD);
    fHuge = MakeFont(54, FW_SEMIBOLD);
    fIcon = MakeFont(18, FW_NORMAL, L"Segoe MDL2 Assets");
    fIconSmall = MakeFont(14, FW_NORMAL, L"Segoe MDL2 Assets");
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    LoadDiary();
    LoadMicSetting();
    WNDCLASSEXW wcex{};
    wcex.cbSize = sizeof(wcex);
    wcex.style = CS_DBLCLKS;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    if (!wcex.hIcon)
        wcex.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wcex.hIconSm = wcex.hIcon;
    wcex.lpszClassName = L"VoiceLabWindow";
    if (!RegisterClassExW(&wcex))
        return 1;
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int ww = std::min(S(1360), int((work.right - work.left) * 0.94));
    int wh = std::min(S(880), int((work.bottom - work.top) * 0.94));
    window = CreateWindowW(wcex.lpszClassName, L"Voice Lab", WS_OVERLAPPEDWINDOW,
                           work.left + (work.right - work.left - ww) / 2, work.top + (work.bottom - work.top - wh) / 2,
                           ww, wh, nullptr, nullptr, hInstance, nullptr);
    if (!window)
        return 2;
    ShowWindow(window, nCmdShow);
    UpdateWindow(window);
    if (command && *command)
    {
        std::wstring p = command;
        if (p.size() > 1 && p.front() == L'"' && p.back() == L'"')
            p = p.substr(1, p.size() - 2);
        try
        {
            audio = voice::LoadWave(p);
            source = std::filesystem::path(p).filename().wstring();
            status = L"Файл открыт. Выделите участок мышью, колесом мыши приблизьте волну.";
            AudioChanged(true);
        }
        catch (const std::exception &e)
        {
            Error(L"Не удалось открыть файл.\n\n" + Widen(e.what()));
        }
    }
    MSG msg{};
    BOOL ret;
    while ((ret = GetMessageW(&msg, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    for (auto f : {fTitle, fHead, fBody, fSmall, fBig, fHuge, fIcon, fIconSmall})
        DeleteObject(f);
    for (auto &image : spectralImages) image.reset();
    gp::GdiplusShutdown(token);
    if (SUCCEEDED(com))
        CoUninitialize();
    return ret < 0 ? 3 : int(msg.wParam);
}
