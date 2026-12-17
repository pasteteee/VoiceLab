#pragma once
#include <string>
namespace voice
{
struct MetricHelpInfo { const char *key; const wchar_t *title; const wchar_t *text; };
inline constexpr MetricHelpInfo MetricHelpCatalog[] = {
    {"f0_mean", L"Средний F0", L"Средняя высота голоса на озвученных кадрах\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get mean; единица Hertz."},
    {"f0_median", L"Медиана F0", L"Типичная высота, менее чувствительная к крайним значениям\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get quantile: 0.5; единица Hertz."},
    {"f0_min", L"Минимум F0", L"Нижняя найденная частота; чувствительна к ошибкам трекера\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get minimum: Parabolic; единица Hertz."},
    {"f0_max", L"Максимум F0", L"Верхняя найденная частота; чувствительна к ошибкам трекера\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get maximum: Parabolic; единица Hertz."},
    {"f0_sd", L"Разброс F0", L"Изменчивость F0 в герцах\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get standard deviation; единица Hertz."},
    {"f0_p05", L"F0: 5-й процентиль", L"Нижняя граница диапазона с исключением крайних значений\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get quantile: 0.05; единица Hertz."},
    {"f0_p95", L"F0: 95-й процентиль", L"Верхняя граница диапазона с исключением крайних значений\n\nРасчёт: Sound → Pitch (raw autocorrelation). Pitch: Get quantile: 0.95; единица Hertz."},
    {"voiced_percent", L"Кадры с тоном", L"Доля кадров с найденным тоном; согласные и паузы тоже могут не иметь F0\n\nРасчёт: Частоты выбранных кандидатов Pitch. 100 * mean(frequencies > 0)."},
    {"hnr_mean", L"HNR", L"Отношение гармонической составляющей к шумовой по кадрам; отрицательные значения допустимы\n\nРасчёт: Sound → Harmonicity (cc). Среднее значений кадров Harmonicity, только определённые и > −200."},
    {"hnr_sd", L"Разброс HNR", L"Насколько меняется HNR во времени\n\nРасчёт: Действительные кадры Harmonicity. sqrt(Σ(x − mean)² / n); деление на число действительных кадров."},
    {"gne", L"GNE", L"Согласованность огибающих частотных полос после обработки LPC; сравнение одинаковых звуков\n\nРасчёт: Sound → Harmonicity (gne) → Matrix. To Harmonicity (gne): 500, 4500, 1000, 500 → Get maximum."},
    {"cpps", L"CPPS", L"Выраженность кепстрального пика над трендом: регулярность гармонической структуры, без универсального порога\n\nРасчёт: Sound → PowerCepstrogram. To PowerCepstrogram → Get CPPS; параметры приведены в PRAAT.md."},
    {"jitter_local", L"Jitter local", L"Средняя абсолютная разница соседних T, делённая на средний T\n\nРасчёт: Sound + Pitch → PointProcess; T — интервалы между импульсами. Get jitter (local) × 100; периоды 0.0001–0.02 с, max factor 1.3."},
    {"jitter_absolute", L"Jitter absolute", L"Средняя абсолютная разница соседних T без нормирования\n\nРасчёт: Sound + Pitch → PointProcess; T — интервалы между импульсами. Get jitter (local, absolute) × 1000000; периоды 0.0001–0.02 с, max factor 1.3."},
    {"jitter_rap", L"Jitter RAP", L"Среднее отклонение T от среднего по трём периодам, делённое на средний T\n\nРасчёт: Sound + Pitch → PointProcess; T — интервалы между импульсами. Get jitter (rap) × 100; периоды 0.0001–0.02 с, max factor 1.3."},
    {"jitter_ppq5", L"Jitter PPQ5", L"Среднее отклонение T от среднего по пяти периодам, делённое на средний T\n\nРасчёт: Sound + Pitch → PointProcess; T — интервалы между импульсами. Get jitter (ppq5) × 100; периоды 0.0001–0.02 с, max factor 1.3."},
    {"jitter_ddp", L"Jitter DDP", L"Средняя абсолютная вторая разность периодов / средний T; DDP = 3 × RAP\n\nРасчёт: Sound + Pitch → PointProcess; T — интервалы между импульсами. Get jitter (ddp) × 100; периоды 0.0001–0.02 с, max factor 1.3."},
    {"shimmer_local", L"Shimmer local", L"Средняя абсолютная разница соседних амплитуд A / средняя A\n\nРасчёт: Sound + PointProcess; A — амплитуды циклов. Get shimmer (local) × 100; те же периоды, max amplitude factor 1.6."},
    {"shimmer_db", L"Shimmer local dB", L"Среднее абсолютное логарифмическое отношение соседних A в децибелах\n\nРасчёт: Sound + PointProcess; A — амплитуды циклов. Get shimmer (local_dB) × 1; те же периоды, max amplitude factor 1.6."},
    {"shimmer_apq3", L"Shimmer APQ3", L"Отклонение A от локального среднего по трём циклам / средняя A\n\nРасчёт: Sound + PointProcess; A — амплитуды циклов. Get shimmer (apq3) × 100; те же периоды, max amplitude factor 1.6."},
    {"shimmer_apq5", L"Shimmer APQ5", L"Отклонение A от локального среднего по пяти циклам / средняя A\n\nРасчёт: Sound + PointProcess; A — амплитуды циклов. Get shimmer (apq5) × 100; те же периоды, max amplitude factor 1.6."},
    {"shimmer_apq11", L"Shimmer APQ11", L"Отклонение A от локального среднего по 11 циклам / средняя A\n\nРасчёт: Sound + PointProcess; A — амплитуды циклов. Get shimmer (apq11) × 100; те же периоды, max amplitude factor 1.6."},
    {"shimmer_dda", L"Shimmer DDA", L"Изменение разностей амплитуд; DDA = 3 × APQ3\n\nРасчёт: Sound + PointProcess; A — амплитуды циклов. Get shimmer (dda) × 100; те же периоды, max amplitude factor 1.6."},
    {"pulse_count", L"Число импульсов", L"Число обнаруженных импульсов\n\nРасчёт: Sound + Pitch + PointProcess → Voice report. Из текста Voice report извлекается Number of pulses × 1."},
    {"period_count", L"Число периодов", L"Число периодов, принятых отчётом\n\nРасчёт: Sound + Pitch + PointProcess → Voice report. Из текста Voice report извлекается Number of periods × 1."},
    {"period_mean", L"Средний период", L"Средняя длительность принятого периода\n\nРасчёт: Sound + Pitch + PointProcess → Voice report. Из текста Voice report извлекается Mean period × 1000."},
    {"period_sd", L"Разброс периода", L"Стандартное отклонение длительности периода\n\nРасчёт: Sound + Pitch + PointProcess → Voice report. Из текста Voice report извлекается Standard deviation of period × 1000."},
    {"voice_break_count", L"Разрывы фонации", L"Число межимпульсных интервалов длиннее 1.25 / pitch floor; при 50 Гц — 25 мс\n\nРасчёт: Sound + Pitch + PointProcess → Voice report. Из текста Voice report извлекается Number of voice breaks × 1."},
    {"voice_break_percent", L"Доля разрывов", L"Доля разрывов внутри анализируемого звука; ведущая и хвостовая тишина не считаются разрывами\n\nРасчёт: Sound + Pitch + PointProcess → Voice report. Из текста Voice report извлекается Degree of voice breaks × 1."},
    {"f1", L"Форманта F1", L"Частота 1-го найденного резонанса; изучение гласных и сравнение тембра\n\nРасчёт: Sound → Formant (burg), только кадры с F0 > 0. Медиана Formant: Get value at time: 1, t, \"hertz\", \"linear\"."},
    {"f2", L"Форманта F2", L"Частота 2-го найденного резонанса; изучение гласных и сравнение тембра\n\nРасчёт: Sound → Formant (burg), только кадры с F0 > 0. Медиана Formant: Get value at time: 2, t, \"hertz\", \"linear\"."},
    {"f3", L"Форманта F3", L"Частота 3-го найденного резонанса; изучение гласных и сравнение тембра\n\nРасчёт: Sound → Formant (burg), только кадры с F0 > 0. Медиана Formant: Get value at time: 3, t, \"hertz\", \"linear\"."},
    {"b1", L"Полоса F1", L"Ширина резонанса F1; характеризует спектральную форму оценки, не диагноз\n\nРасчёт: Sound → Formant (burg), только кадры с F0 > 0. Медиана formants.get_bandwidth_at_time(1, time)."},
    {"b2", L"Полоса F2", L"Ширина резонанса F2; характеризует спектральную форму оценки, не диагноз\n\nРасчёт: Sound → Formant (burg), только кадры с F0 > 0. Медиана formants.get_bandwidth_at_time(2, time)."},
    {"b3", L"Полоса F3", L"Ширина резонанса F3; характеризует спектральную форму оценки, не диагноз\n\nРасчёт: Sound → Formant (burg), только кадры с F0 > 0. Медиана formants.get_bandwidth_at_time(3, time)."},
    {"intensity_mean", L"Интенсивность", L"Средняя интенсивность относительно опоры Praat 20 мкПа. У WAV без калибровки это не измеренный SPL\n\nРасчёт: Sound → Intensity (окно Kaiser, вычитание среднего). intensity.get_average(); энергетическое усреднение."},
    {"rms_dbfs", L"Уровень RMS", L"Средний цифровой уровень всего участка; нижнее численное ограничение −240 dBFS\n\nРасчёт: Отсчёты Sound. 20*log10(max(Get root-mean-square,1e-12))."},
    {"peak_dbfs", L"Пиковый уровень", L"Пик цифровых отсчётов без интерполяции; основание для запаса и нормализации\n\nРасчёт: Отсчёты Sound. Get absolute extremum: None → 20*log10(max(peak,1e-12))."},
    {"speaking_dbfs", L"Уровень без пауз", L"Уровень звучащих кадров без выделенных тихих интервалов\n\nРасчёт: Intensity → dBFS + TextGrid пауз. Intensity − 93.9794 дБ; исключить паузы; 10*log10(mean(10(level/10)))."},
    {"level_sd", L"Разброс уровня", L"Изменчивость уровня без пауз, не минимальная и максимальная громкость\n\nРасчёт: Те же звучащие кадры Intensity. sqrt(Σ(x − mean)² / n) по звучащим кадрам."},
    {"clipped_percent", L"Перегрузка", L"Доля отсчётов у цифрового предела. Это прямой подсчёт по отсчётам Sound (Formula + Get sum), а не отдельная команда анализа голоса Praat\n\nРасчёт: Цифровые отсчёты Sound. 100 * count(abs(samples) >= 0.999) / sample_count."},
    {"pauses_percent", L"Паузы", L"Доля тишины по порогу −25 дБ от максимума; не доля всех кадров без F0\n\nРасчёт: Intensity → TextGrid (silences). 100 * sum(end-start of silent intervals) / duration."},
    {"pause_count", L"Число пауз", L"Количество достаточно длинных тихих пауз; границы сглажены окном Intensity\n\nРасчёт: Те же интервалы TextGrid. Число silent-интервалов длиной ≥0.25 с, включая начало/конец записи."},
    {"syllable_rate_estimate", L"Оценка темпа", L"Приблизительный темп по энергетическим пикам; не распознавание настоящих слогов\n\nРасчёт: Сглаженный контур Praat Intensity + TextGrid. Среднее по 7 кадрам; пики со спадом ≥3 дБ и расстоянием ≥0.1 с; число / время без пауз."},
    {"duration", L"Длительность", L"Продолжительность анализируемого фрагмента\n\nРасчёт: Выделенные цифровые отсчёты и sample rate. Get total duration; фактически sample_count / rate."},
    {"note", L"Средняя нота", L"Ближайшая музыкальная нота к средней F0, найденной Praat.\n\nРасчёт: MIDI = round(69 + 12 × log2(F0 / 440)); Ля4 = 440 Гц. Это нота средней частоты участка."},
    {"spread", L"Разброс тона", L"Насколько высота отклоняется от средней; 100 центов = полутон.\n\nРасчёт VoiceLab по озвученным кадрам Pitch Praat: корень из среднего квадрата 1200 × log2(F0 кадра / средней F0). Паузы исключаются."},
    {"range", L"Диапазон", L"Размах высоты без крайних 5% значений с каждой стороны.\n\nРасчёт VoiceLab по кадрам Pitch Praat: 12 × log2(P95 / P05), в полутонах. Диапазон этого участка, а не полный певческий диапазон."},
    {"phonation", L"Непрерывный тон", L"Самый длинный участок с найденным тоном.\n\nРасчёт VoiceLab по временам кадров Pitch Praat; допускаются пропуски до 50 мс. Длительность пробега включает шаг кадра. Это длительность звучания, не объём лёгких."},
    {"intonation", L"Разброс интонации", L"Насколько меняется высота в речи, в полутонах.\n\nРасчёт VoiceLab по озвученным кадрам Pitch Praat: корень из среднего квадрата 12 × log2(F0 / медианы F0). Больший разброс сам по себе не означает лучшую речь."},
    {"headroom", L"Запас до предела", L"На сколько можно поднять уровень до цифрового предела.\n\nРасчёт VoiceLab: минус peak_dbfs. При пике выше единицы запас отрицательный. Для практически нулевого сигнала не показывается."},
    {"in_tune", L"Попадание в ноту", L"Доля озвученных кадров рядом с целевой нотой.\n\nРасчёт VoiceLab по F0 Praat: при выбранной цели — отклонение не более ±50 центов; при «Любая» — ±25 центов от ближайшей ноты каждого кадра. Паузы не входят в знаменатель."},
    {"register", L"Условный регистр", L"Техническая подпись по средней F0 Praat.\n\nПороги VoiceLab: ниже 100 Гц — бас, 140 — баритон, 180 — тенор, 220 — альт, 280 — меццо; выше — сопрано. Это не определение певческого типа голоса."},
    {"index", L"Акустический индекс", L"Условная шкала 0–100 для сравнения попыток в одинаковых условиях; не показатель здоровья.\n\nVoiceLab: 100 × (0,6H + 0,2J + 0,2S), где H = (HNR−6)/14, J = (2,5−jitter)/1,9, S = (10−shimmer)/7. Каждая часть ограничена 0…1; недоступные J/S заменяются H. Исходные числа получены Praat."},
};
inline const MetricHelpInfo *FindMetricHelp(const std::string &key)
{
    for (const auto &entry : MetricHelpCatalog) if (key == entry.key) return &entry;
    return nullptr;
}
}
