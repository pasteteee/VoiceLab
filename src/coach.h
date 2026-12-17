#pragma once
#include "insights.h"
#include <limits>

namespace voice
{
enum class Goal { Overview, Steady, Speech };
struct SteadySegment
{
    bool available = false;
    double begin = 0, end = 0, spreadCents = 0, levelSd = 0, coverage = 0;
};
// This is an application selection heuristic over the Praat contour, not jitter.
inline SteadySegment FindSteadySegment(const Result &r, double requested = 2)
{
    SteadySegment best;
    if (!r.praatAvailable || r.clipped >= .1 || r.rmsDb < -60 || r.frames.size() < 2 || requested < 1) return best;
    const double hop = r.frames[1].time - r.frames[0].time;
    if (hop <= 0) return best;
    const double length = std::min(requested, r.frames.back().time - r.frames.front().time + hop);
    if (length < 1 - 1e-8) return best;
    const size_t n = r.frames.size();
    struct Sum { double count = 0, log = 0, log2 = 0, db = 0, db2 = 0; };
    std::vector<Sum> sums(n + 1);
    for (size_t i = 0; i < n; ++i)
    {
        sums[i + 1] = sums[i];
        const auto &f = r.frames[i];
        if (f.hz <= 0 || !std::isfinite(f.hz) || !std::isfinite(f.db)) continue;
        double v = std::log2(f.hz);
        auto &s = sums[i + 1];
        s.count += 1; s.log += v; s.log2 += v * v; s.db += f.db; s.db2 += f.db * f.db;
    }
    double bestScore = std::numeric_limits<double>::infinity();
    size_t right = 0;
    for (size_t left = 0; left < n; ++left)
    {
        while (right < n && r.frames[right].time - r.frames[left].time < length - hop / 2) ++right;
        if (right <= left || r.frames[right - 1].time - r.frames[left].time + hop < length - hop / 2) break;
        const auto &a = sums[left], &b = sums[right];
        double count = b.count - a.count;
        double coverage = count / std::max(1.0, length / hop);
        if (count < 15 || coverage < .85) continue;
        double mean = (b.log - a.log) / count, level = (b.db - a.db) / count;
        double spread = 1200 * std::sqrt(std::max(0.0, (b.log2 - a.log2) / count - mean * mean));
        double sd = std::sqrt(std::max(0.0, (b.db2 - a.db2) / count - level * level));
        double score = spread + 4 * sd + 100 * std::max(0.0, 1 - coverage);
        if (score < bestScore)
        {
            bestScore = score;
            best = {true, std::max(r.begin, r.frames[left].time - hop / 2),
                    std::min(r.end, r.frames[right - 1].time + hop / 2), spread, sd, std::min(1.0, coverage)};
        }
    }
    return best;
}
struct Coaching
{
    std::wstring title, explanation, recording, pitch, noise, timbre, speech;
    bool canNormalize = false;
    double headroom = 0, gainToMinus3 = 0;
    bool hasLevel = false;
    SteadySegment segment;
};
inline Coaching Coach(const Result &r, Goal goal)
{
    Coaching c;
    c.title = L"Начните с записи";
    c.explanation = L"Запишите 3–5 секунд ровного звука или 10–20 секунд речи. Выводы будут основаны на этом участке.";
    if (!r.praatAvailable) return c;
    const auto d = Daily(r);
    const double duration = r.end - r.begin;
    const double peak = r.Value("peak_dbfs", -240);
    c.hasLevel = peak > -120;
    c.headroom = -peak;
    c.gainToMinus3 = -3 - peak;
    c.canNormalize = c.hasLevel && r.clipped < .1 && std::abs(c.gainToMinus3) > .1;
    c.segment = FindSteadySegment(r);
    c.recording = L"RMS " + Fixed(r.rmsDb, 1) + L" dBFS; пик " + Fixed(peak, 1) +
                  L" dBFS; у предела " + Fixed(r.clipped, 2) + L" % отсчётов.";
    if (c.hasLevel) c.recording += L" Запас до 0 dBFS: " + Fixed(c.headroom, 1) + L" дБ.";
    c.pitch = d.tone ? L"Средний тон " + Fixed(r.mean, 1) + L" Гц (" + NoteName(d.noteMidi) +
        L"); диапазон " + Fixed(d.rangeSemitones, 1) + L" полутона; разброс " + Fixed(SpreadCents(r), 1) + L" ц."
        : L"Устойчивый тон не выделен. Тишина, согласные и шум могут не иметь F0.";
    c.noise = r.hasHnr ? L"HNR " + Fixed(r.hnrDb, 1) + L" дБ: " +
        (r.hnrDb < 0 ? std::wstring(L"шумовая составляющая преобладает в оценке Praat. Проверьте фон и выберите звучащий участок.")
                     : std::wstring(L"гармоническая составляющая преобладает в оценке Praat. Сравнивайте одинаковые звуки и условия."))
        : L"HNR недоступен. Для сравнения повторите устойчивую гласную при одинаковом расстоянии до микрофона.";
    c.noise += L" CPPS и GNE сохраняются для сравнения с образцом; единого порога качества здесь нет.";
    c.timbre = r.Value("f1") > 0 && r.Value("f2") > 0
        ? L"F1 " + Fixed(r.Value("f1"), 0) + L" Гц, F2 " + Fixed(r.Value("f2"), 0) +
          L" Гц. На одинаковой гласной сравнивайте резонансы и их контуры на спектрограмме. Это не распознавание буквы."
        : L"Форманты недоступны. Для исследования тембра запишите отдельную гласную; изучите F1–F3 на спектрограмме.";
    c.speech = d.pauses >= 0 ? L"Тишина " + Fixed(d.pauses, 1) + L" %; пауз от 0,25 с: " +
        std::to_wstring(d.pauseCount) + L". " : L"Для пауз недостаточно данных. ";
    c.speech += d.syllableRate >= 0 ? L"Темп ≈ " + Fixed(d.syllableRate, 1) + L" пиков/с; это приближение к слогам, без распознавания речи."
                                                 : L"Для приблизительного темпа нужно хотя бы 1 с звучания.";
    if (r.clipped >= .1)
    {
        c.title = L"Сначала исправьте перегрузку";
        c.explanation = L"У предела " + Fixed(r.clipped, 2) + L" % отсчётов. Уменьшите усиление или отодвиньте микрофон и перезапишите: нормализация не восстановит срезанные пики.";
    }
    else if (!c.hasLevel || r.rmsDb < -60)
    {
        c.title = L"Сначала получите слышимую запись";
        c.explanation = L"Уровень слишком мал для уверенного сравнения. Проверьте микрофон и расстояние. Усиление готового файла также усилит его фон.";
    }
    else if (r.rmsDb < -42)
    {
        c.title = L"Запись тихая";
        c.explanation = L"Поднесите микрофон ближе. Для готового файла кнопка «Пик −3 dBFS» изменит общий уровень с возможностью отмены; фон тоже станет громче.";
    }
    else if (duration < 1 || !d.tone)
    {
        c.title = L"Не хватает звучащего материала";
        c.explanation = L"Выделите участок с голосом. Для анализа устойчивости нужен хотя бы 1 с, для ровного звука лучше 3–5 с.";
    }
    else if (goal == Goal::Speech)
    {
        c.title = duration < 10 ? L"Для речи нужен более длинный отрывок" : L"Репетируйте подачу речи";
        c.explanation = duration < 10 ? L"Запишите 10–20 секунд обычной речи: короткий звук не характеризует темп и паузы."
            : d.syllableRate > 5.5 ? L"Пики интенсивности идут часто. Повторите тот же текст медленнее, затем сравните темп и паузы с образцом."
            : d.pauses >= 0 && d.pauses < 8 ? L"В этом отрывке мало тихих пауз. Повторите текст с паузами между мыслями и сравните две попытки."
            : L"Сохраните этот отрывок как образец, повторите тот же текст и сравните темп, паузы и интонацию.";
    }
    else if (goal == Goal::Steady)
    {
        c.title = SpreadCents(r) < 25 ? L"Тон удерживается ровно" : L"Потренируйте удержание тона";
        c.explanation = L"Разброс " + Fixed(SpreadCents(r), 1) + L" ц; непрерывный тон " + Fixed(d.phonation, 1) +
            L" с. Найдите ровный участок, сохраните образец и повторите звук на той же высоте и громкости.";
    }
    else
    {
        c.title = L"Выберите задачу для полезного сравнения";
        c.explanation = L"«Ровный звук» помогает удерживать высоту, «Речь» — сравнивать темп и паузы. Все измерения остаются ниже в общих разделах.";
    }
    return c;
}
inline std::wstring CompareAttempts(const Result &current, const Result &reference, Goal goal)
{
    if (!current.praatAvailable || !reference.praatAvailable || current.praatVersion != reference.praatVersion ||
        current.clipped >= .1 || reference.clipped >= .1 || current.end - current.begin < 1 || reference.end - reference.begin < 1)
        return L"Сравнение недоступно: нужны записи от 1 с, без перегрузки и с одной версией Praat.";
    const auto a = Daily(current), b = Daily(reference);
    if (!a.tone || !b.tone) return L"В одной из попыток недостаточно кадров с тоном.";
    auto delta = [](double value, int digits) { return (value >= 0 ? L"+" : L"") + Fixed(value, digits); };
    std::wstring output;
    if (goal == Goal::Speech)
    {
        if (current.end - current.begin < 10 || reference.end - reference.begin < 10)
            return L"Для сравнения речи возьмите два отрывка одного текста длиной от 10 с.";
        if (a.syllableRate >= 0 && b.syllableRate >= 0)
            output += L"Темп: " + delta(a.syllableRate - b.syllableRate, 2) + L" пиков/с. ";
        if (a.pauses >= 0 && b.pauses >= 0) output += L"Паузы: " + delta(a.pauses - b.pauses, 1) + L" п.п. ";
        output += L"Разброс интонации: " + delta(a.expressiveness - b.expressiveness, 2) + L" полутона. ";
    }
    else
    {
        output += L"Разброс тона: " + delta(SpreadCents(current) - SpreadCents(reference), 1) + L" ц. ";
        output += L"Непрерывный тон: " + delta(a.phonation - b.phonation, 2) + L" с. ";
        if (current.jitter >= 0 && reference.jitter >= 0)
            output += L"Jitter: " + delta(current.jitter - reference.jitter, 3) + L" п.п. ";
        if (current.shimmer >= 0 && reference.shimmer >= 0)
            output += L"Shimmer: " + delta(current.shimmer - reference.shimmer, 3) + L" п.п. ";
    }
    struct Difference { const char *key; const wchar_t *name; const wchar_t *unit; int digits; };
    for (const auto &item : {Difference{"hnr_mean", L"HNR", L" дБ", 1},
         {"cpps", L"CPPS", L" дБ", 1}, {"gne", L"GNE", L"", 3},
         {"f1", L"F1", L" Гц", 1}, {"f2", L"F2", L" Гц", 1}, {"f3", L"F3", L" Гц", 1}})
    {
        const auto *x = current.Metric(item.key), *y = reference.Metric(item.key);
        if (x && y && x->available && y->available)
        {
            output += std::wstring(item.name) + L": " + delta(x->value - y->value, item.digits) + item.unit + L". ";
        }
    }
    if (std::abs(a.loudness - b.loudness) > 6) output += L"Уровни отличаются более чем на 6 дБ; условия записи могли измениться. ";
    return output + L"Это изменения относительно образца, а не оценка здоровья.";
}
}
