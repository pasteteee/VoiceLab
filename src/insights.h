#pragma once
#include "analysis.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace voice
{
// Product heuristics for a sustained-vowel exercise, not clinical thresholds.
struct Insights
{
    bool usable = false;
    bool toneAvailable = false;
    bool preliminary = false;
    double spreadCents = -1;
    std::wstring quality = L"Добавьте запись",
                 advice = L"Откройте WAV или запишите протяжное «а» 3–5 секунд.";
    std::wstring stability = L"Пока нет оценки",
                 exercise = L"После анализа здесь появится подсказка для удержания тона.";
    std::wstring note;
};
inline std::wstring Fixed(double v, int digits = 1)
{
    wchar_t buffer[80];
    swprintf(buffer, 80, L"%.*f", digits, v);
    return buffer;
}
inline double SpreadCents(const Result &r)
{
    if (r.mean <= 0)
        return -1;
    double sum = 0;
    int count = 0;
    for (auto frame : r.frames)
        if (frame.hz > 0)
        {
            double cents = 1200 * std::log2(frame.hz / r.mean);
            sum += cents * cents;
            ++count;
        }
    return count ? std::sqrt(sum / count) : -1;
}
inline Insights Explain(const Result &r)
{
    Insights s;
    if (r.end <= r.begin)
        return s;
    int voicedFrames = 0;
    for (auto f : r.frames)
        if (f.hz > 0 && std::isfinite(f.hz))
            ++voicedFrames;
    s.toneAvailable = r.mean > 0 && std::isfinite(r.mean) && voicedFrames > 0;
    s.usable = s.toneAvailable;
    s.preliminary = voicedFrames < 20 || r.confidence < 0.7 || r.voiced < 50 || r.clipped >= 0.1;
    s.quality = r.clipped >= 0.1 ? L"Есть перегрузка" : r.rmsDb < -40 ? L"Тихая запись" : L"Запись прочитана";
    s.advice =
        L"Участок " + Fixed(r.end - r.begin, 2) + L" с; тон найден в " + Fixed(r.voiced, 0) + L" % кадров.";
    if (!s.toneAvailable)
    {
        s.stability = L"Тон не выделен";
        s.exercise = L"Нет повторяющихся колебаний в настроенном диапазоне. Выберите другой участок.";
        return s;
    }
    s.spreadCents = SpreadCents(r);
    if (s.spreadCents < 0)
        return s;
    if (s.spreadCents < 25)
    {
        s.stability = L"Тон удерживается ровно";
        s.exercise = L"Попробуйте удержать такой же тон 5 секунд без изменения громкости.";
    }
    else if (s.spreadCents < 75)
    {
        s.stability = L"Тон немного меняется";
        s.exercise = L"Повторите «а» на удобной высоте и старайтесь не повышать тон к концу.";
    }
    else
    {
        s.stability = L"Высота заметно меняется";
        s.exercise =
            L"Для тренировки выберите один удобный тон. Для обычной речи изменение высоты естественно.";
    }
    if (s.preliminary)
    {
        s.stability = s.spreadCents < 25   ? L"Предварительно: ровный тон"
                      : s.spreadCents < 75 ? L"Предварительно: тон меняется"
                                           : L"Предварительно: большой разброс";
        s.exercise = L"Оценка по найденным кадрам участка " + Fixed(r.end - r.begin, 2) +
                     L" с. Данных мало или периодичность слабая.";
    }
    int midi = int(std::lround(69 + 12 * std::log2(r.mean / 440.0)));
    const wchar_t *names[] = {L"До",  L"До♯",  L"Ре",    L"Ре♯", L"Ми",  L"Фа",
                              L"Фа♯", L"Соль", L"Соль♯", L"Ля",  L"Ля♯", L"Си"};
    double target = 440 * std::pow(2.0, (midi - 69) / 12.0);
    double offset = 1200 * std::log2(r.mean / target);
    s.note = std::wstring(names[(midi % 12 + 12) % 12]) + std::to_wstring(midi / 12 - 1) + L" · " +
             (offset >= 0 ? L"+" : L"") + Fixed(offset, 0) + L" ц. · разброс " + Fixed(s.spreadCents, 0) +
             L" ц.";
    return s;
}
inline std::wstring Compare(const Result &current, const Result &reference)
{
    if (!Explain(current).usable || !Explain(reference).usable)
        return L"В одном из участков не найден тон.";
    double delta = SpreadCents(current) - SpreadCents(reference);
    std::wstring text = std::abs(delta) < 5 ? L"Ровность тона почти не изменилась."
                        : delta < 0         ? L"Тон ровнее, чем в образце."
                                            : L"Высота меняется сильнее, чем в образце.";
    auto change = [](double a, double b, double tolerance) -> std::wstring {
        double d = a - b;
        return std::abs(d) < tolerance ? L"примерно те же" : d < 0 ? L"меньше" : L"больше";
    };
    if (current.jitter >= 0 && reference.jitter >= 0 && current.shimmer >= 0 && reference.shimmer >= 0)
        text += L"\nМикроколебания тона: " + change(current.jitter, reference.jitter, 0.05) + L"." +
                L"\nКолебания амплитуды: " + change(current.shimmer, reference.shimmer, 0.1) + L".";
    if (current.gne >= 0 && reference.gne >= 0)
        text += L"\nGNE: " + Fixed(reference.gne, 2) + L" → " + Fixed(current.gne, 2) + L".";
    return text;
}

// ---- Everyday metrics: what a non-specialist can read and act on ----

inline int Midi(double hz)
{
    return int(std::lround(69 + 12 * std::log2(hz / 440.0)));
}
inline double NoteHz(int midi)
{
    return 440 * std::pow(2.0, (midi - 69) / 12.0);
}
inline double CentsFrom(double hz, int midi)
{
    return 1200 * std::log2(hz / NoteHz(midi));
}
inline std::wstring NoteName(int midi)
{
    const wchar_t *names[] = {L"До",  L"До♯",  L"Ре",    L"Ре♯", L"Ми",  L"Фа",
                              L"Фа♯", L"Соль", L"Соль♯", L"Ля",  L"Ля♯", L"Си"};
    return std::wstring(names[(midi % 12 + 12) % 12]) + std::to_wstring(midi / 12 - 1);
}
inline std::wstring NoteLatin(int midi)
{
    const wchar_t *names[] = {L"C", L"C♯", L"D", L"D♯", L"E", L"F", L"F♯", L"G", L"G♯", L"A", L"A♯", L"B"};
    return std::wstring(names[(midi % 12 + 12) % 12]) + std::to_wstring(midi / 12 - 1);
}
// Periodic correlation r of a frame expressed as harmonics-to-noise ratio in dB.
inline double FrameHnr(double r)
{
    if (r <= 0)
        return -1;
    r = std::min(r, 0.99999);
    return 10 * std::log10(r / (1 - r));
}
inline std::wstring VoiceRegister(double hz)
{
    if (hz <= 0)
        return L"—";
    return hz < 100   ? L"Бас"
           : hz < 140 ? L"Баритон"
           : hz < 180 ? L"Тенор"
           : hz < 220 ? L"Альт"
           : hz < 280 ? L"Меццо-сопрано"
                      : L"Сопрано";
}
inline double Percentile(std::vector<double> v, double p)
{
    if (v.empty())
        return 0;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(p * (v.size() - 1) + 0.5))];
}

struct Everyday
{
    bool tone = false;
    int noteMidi = 0;
    double noteCents = 0;
    std::wstring registerName = L"—";
    int lowMidi = 0, highMidi = 0;
    double rangeSemitones = -1;
    // Voice health: 0..100 built from HNR, jitter and shimmer.
    double clarityScore = -1;
    std::wstring clarityLabel = L"—", clarityHint;
    std::wstring tremorLabel = L"—";
    double phonation = 0; // longest continuous voiced sound, s
    // Singing: share of voiced frames close to the target (or nearest) note.
    double inTune = -1;
    // Speech
    double pauses = -1;
    int pauseCount = 0;
    double expressiveness = -1; // spread of pitch, semitones
    std::wstring expressLabel = L"—";
    double syllableRate = -1;
    std::wstring tempoLabel = L"—";
    double loudness = -120, loudnessSpread = -1;
    std::wstring loudnessLabel = L"—";
    std::wstring advice = L"Запишите голос или откройте WAV — здесь появится короткий вывод.";
};

// targetMidi < 0: singing accuracy is measured against the nearest note of every frame.
inline Everyday Daily(const Result &r, int targetMidi = -1)
{
    Everyday d;
    if (r.end <= r.begin || r.frames.empty())
        return d;
    const double hop = r.frames.size() > 1 ? r.frames[1].time - r.frames[0].time : 0.01;
    std::vector<double> voiced, levels;
    for (auto &f : r.frames)
    {
        levels.push_back(f.db);
        if (f.hz > 0)
            voiced.push_back(f.hz);
    }
    // Loudness, pauses and tempo do not need a pitch.
    double noise = Percentile(levels, 0.1), loud = Percentile(levels, 0.98);
    double threshold = loud - noise >= 12 ? noise + 0.3 * (loud - noise) : -1e9;
    int silent = 0, run = 0;
    double energy = 0;
    std::vector<double> speaking;
    for (auto &f : r.frames)
    {
        if (f.db < threshold)
        {
            ++silent;
            ++run;
            continue;
        }
        if (run * hop >= 0.25)
            ++d.pauseCount;
        run = 0;
        speaking.push_back(f.db);
        energy += std::pow(10.0, f.db / 10);
    }
    d.pauses = 100.0 * silent / r.frames.size();
    if (!speaking.empty())
    {
        d.loudness = 10 * std::log10(std::max(1e-12, energy / speaking.size()));
        double m = 0;
        for (double v : speaking)
            m += v;
        m /= speaking.size();
        double s = 0;
        for (double v : speaking)
            s += (v - m) * (v - m);
        d.loudnessSpread = std::sqrt(s / speaking.size());
    }
    d.loudnessLabel = r.clipped >= 0.1        ? L"Перегрузка"
                      : d.loudness < -42      ? L"Тихо"
                      : d.loudness > -10      ? L"Очень громко"
                      : d.loudnessSpread > 8 ? L"Неровно"
                                              : L"Нормально";
    // Syllables ~ peaks of the smoothed level envelope with at least 3 dB dip between them.
    double speakingTime = speaking.size() * hop;
    if (speakingTime >= 1 && threshold > -1e8)
    {
        std::vector<double> env(levels.size());
        for (size_t i = 0; i < levels.size(); ++i)
        {
            double s = 0;
            int c = 0;
            for (size_t j = i >= 3 ? i - 3 : 0; j <= std::min(levels.size() - 1, i + 3); ++j, ++c)
                s += levels[j];
            env[i] = s / c;
        }
        int peaks = 0;
        double dip = env[0];
        size_t last = 0;
        for (size_t i = 1; i + 1 < env.size(); ++i)
        {
            dip = std::min(dip, env[i]);
            if (env[i] > threshold && env[i] >= env[i - 1] && env[i] > env[i + 1] && env[i] - dip >= 3 &&
                (peaks == 0 || (i - last) * hop >= 0.1))
            {
                ++peaks;
                last = i;
                dip = env[i];
            }
        }
        d.syllableRate = peaks / speakingTime;
        d.tempoLabel = d.syllableRate < 2.5 ? L"Медленно" : d.syllableRate < 5.5 ? L"Обычный темп" : L"Быстро";
    }
    if (r.praatAvailable)
    {
        d.pauses = r.Value("pauses_percent");
        d.pauseCount = int(r.Value("pause_count", 0));
        d.loudness = r.Value("speaking_dbfs", r.rmsDb);
        d.loudnessSpread = r.Value("level_sd");
        d.syllableRate = r.Value("syllable_rate_estimate");
        d.tempoLabel = d.syllableRate < 0 ? L"—" : d.syllableRate < 2.5 ? L"Медленно"
                      : d.syllableRate < 5.5 ? L"Обычный темп" : L"Быстро";
        d.loudnessLabel = r.clipped >= 0.1 ? L"Перегрузка" : d.loudness < -42 ? L"Тихо"
                         : d.loudness > -10 ? L"Очень громко" : d.loudnessSpread > 8 ? L"Неровно" : L"Нормально";
    }
    // A few stray frames in room noise are not a voice.
    if (voiced.size() < 15 || r.mean <= 0)
    {
        d.advice = d.loudness < -42 ? L"Звук слишком тихий. Поднесите микрофон ближе и повторите."
                                    : L"Голос не найден. Выделите участок, где звучит голос.";
        return d;
    }
    d.tone = true;
    d.noteMidi = Midi(r.mean);
    d.noteCents = CentsFrom(r.mean, d.noteMidi);
    d.registerName = VoiceRegister(r.mean);
    double low = Percentile(voiced, 0.05), high = Percentile(voiced, 0.95);
    if (r.praatAvailable)
    {
        low = r.Value("f0_p05", low);
        high = r.Value("f0_p95", high);
    }
    d.lowMidi = Midi(low);
    d.highMidi = Midi(high);
    d.rangeSemitones = 12 * std::log2(high / low);
    // Expressiveness: spread around the median, in semitones.
    double median = Percentile(voiced, 0.5), s = 0;
    for (double hz : voiced)
    {
        double st = 12 * std::log2(hz / median);
        s += st * st;
    }
    d.expressiveness = std::sqrt(s / voiced.size());
    d.expressLabel = d.expressiveness < 1.5   ? L"Монотонно"
                     : d.expressiveness < 3.5 ? L"Спокойно"
                     : d.expressiveness < 6   ? L"Выразительно"
                                              : L"Очень эмоционально";
    // Longest voiced stretch; gaps up to 50 ms are tolerated.
    double first = -1, lastVoiced = -1;
    for (auto &f : r.frames)
    {
        if (f.hz <= 0)
        {
            if (first >= 0 && f.time - lastVoiced > 0.05)
                first = -1;
            continue;
        }
        if (first < 0)
            first = f.time;
        lastVoiced = f.time;
        d.phonation = std::max(d.phonation, lastVoiced - first + hop);
    }
    int good = 0;
    for (double hz : voiced)
    {
        double c = targetMidi >= 0 ? CentsFrom(hz, targetMidi) : CentsFrom(hz, Midi(hz));
        if (std::abs(c) <= (targetMidi >= 0 ? 50 : 25))
            ++good;
    }
    d.inTune = 100.0 * good / voiced.size();
    if (r.jitter >= 0 && r.shimmer >= 0)
        d.tremorLabel = r.jitter < 1 && r.shimmer < 6 ? L"Слабое" : r.jitter < 2 ? L"Умеренное" : L"Сильное";
    if (r.hasHnr)
    {
        auto unit = [](double v, double good, double bad) { return std::clamp((bad - v) / (bad - good), 0.0, 1.0); };
        double h = std::clamp((r.hnrDb - 6) / (20 - 6), 0.0, 1.0);
        double j = r.jitter >= 0 ? unit(r.jitter, 0.6, 2.5) : h;
        double sh = r.shimmer >= 0 ? unit(r.shimmer, 3, 10) : h;
        d.clarityScore = 100 * (0.6 * h + 0.2 * j + 0.2 * sh);
        if (d.clarityScore >= 75)
        {
            d.clarityLabel = L"Индекс от 75";
            d.clarityHint = L"Высокое значение условного акустического индекса. Сравнивайте одинаковые звуки в одинаковых условиях.";
        }
        else if (d.clarityScore >= 50)
        {
            d.clarityLabel = L"Индекс 50–74";
            d.clarityHint = L"Промежуточное значение условного индекса. Посмотрите HNR, jitter и shimmer отдельно и сравните с образцом.";
        }
        else
        {
            d.clarityLabel = L"Индекс ниже 50";
            d.clarityHint = L"Низкое значение условного индекса. Проверьте фон, уровень и выбранный фрагмент. Это не оценка здоровья.";
        }
    }
    if (r.clipped >= 0.1)
        d.advice = L"Запись перегружена — отодвиньте микрофон или говорите тише, иначе оценки неточны.";
    else if (d.loudness < -42)
        d.advice = L"Запись тихая — поднесите микрофон ближе, чтобы оценки были точнее.";
    else if (d.clarityScore >= 0 && d.clarityScore < 50)
        d.advice = d.clarityHint;
    else
        d.advice = L"Средний тон " + NoteName(d.noteMidi) + L" (" + Fixed(r.mean, 0) + L" Гц), регистр — " +
                   d.registerName + L". " +
                   (d.clarityScore >= 0 ? L"Чистота голоса " + Fixed(d.clarityScore, 0) + L" из 100." : L"");
    return d;
}
} // namespace voice
