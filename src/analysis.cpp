#include "analysis.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <stdexcept>
namespace voice
{
constexpr double pi = 3.14159265358979323846;
static bool Stop(const std::atomic_bool *c)
{
    return c && c->load();
}
// Windowed-sinc low-pass interpolation prevents aliasing during downsampling.
static std::vector<double> Resample(const Audio &a, double begin, double end, int rate,
                                    const std::atomic_bool *cancel)
{
    size_t count = size_t((end - begin) * rate);
    std::vector<double> y(count);
    double cutoff = std::min(1.0, double(rate) / a.rate) * 0.94;
    int radius = int(std::ceil(24 / cutoff));
    for (size_t i = 0; i < count; ++i)
    {
        if ((i & 1023) == 0 && Stop(cancel))
            return {};
        double pos = (begin + double(i) / rate) * a.rate, sum = 0, w = 0;
        int center = int(pos);
        for (int j = center - radius; j <= center + radius; ++j)
        {
            if (j < 0 || j >= int(a.samples.size()))
                continue;
            double d = pos - j;
            if (std::abs(d) >= radius)
                continue;
            double z = pi * d * cutoff;
            double k = (std::abs(z) < 1e-12 ? cutoff : std::sin(z) / (pi * d)) *
                       (0.5 + 0.5 * std::cos(pi * d / radius));
            sum += a.samples[j] * k;
            w += k;
        }
        y[i] = w ? sum / w : 0;
    }
    return y;
}
static void FFT(std::vector<std::complex<double>> &a, bool inverse = false)
{
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        std::complex<double> wlen = std::polar(1.0, (inverse ? 2 : -2) * pi / len);
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w = 1;
            for (size_t j = 0; j < len / 2; ++j)
            {
                auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
    if (inverse)
        for (auto &v : a)
            v /= double(n);
}
// Educational GNE variant: frame-wise LPC residual, Hilbert envelopes,
// five non-overlapping 1 kHz Hann bands, maximum correlation at +/-0.3 ms.
// The band grid and aggregation differ from Praat; never label this clinical GNE.
static double GNE(const std::vector<double> &x, const std::atomic_bool *cancel)
{
    int n = 1024;
    while (n > int(x.size()) && n > 128)
        n /= 2;
    if (n > int(x.size()))
        return -1;
    const int hop = n / 2, order = 13, edge = n / 10;
    std::vector<double> scores;
    for (int start = 0; start + n <= int(x.size()); start += hop)
    {
        if (Stop(cancel))
            return -1;
        double power = 0;
        for (int i = 0; i < n; ++i)
            power += x[start + i] * x[start + i];
        if (power / n < 1e-7)
            continue;
        double r[order + 1] = {}, a[order + 1] = {};
        a[0] = 1;
        for (int k = 0; k <= order; ++k)
            for (int i = k; i < n; ++i)
                r[k] += x[start + i] * x[start + i - k];
        double error = r[0] + 1e-12;
        for (int k = 1; k <= order; ++k)
        {
            double q = r[k];
            for (int j = 1; j < k; ++j)
                q += a[j] * r[k - j];
            double reflection = std::clamp(-q / error, -0.99, 0.99);
            double old[order + 1];
            std::copy(a, a + order + 1, old);
            for (int j = 1; j < k; ++j)
                a[j] = old[j] + reflection * old[k - j];
            a[k] = reflection;
            error *= 1 - reflection * reflection;
        }
        std::vector<std::complex<double>> spectrum(n);
        for (int i = order; i < n; ++i)
        {
            double v = x[start + i];
            for (int k = 1; k <= order; ++k)
                v += a[k] * x[start + i - k];
            spectrum[i] = v * (0.5 - 0.5 * std::cos(2 * pi * i / (n - 1)));
        }
        FFT(spectrum);
        std::vector<std::vector<double>> env;
        for (int band = 0; band < 5; ++band)
        {
            double center = 500 + 1000 * band;
            std::vector<std::complex<double>> s(n);
            for (int k = 1; k < n / 2; ++k)
            {
                double f = k * 10000.0 / n;
                if (std::abs(f - center) < 500)
                    s[k] = 2.0 * spectrum[k] * (0.5 + 0.5 * std::cos(2 * pi * (f - center) / 1000));
            }
            FFT(s, true);
            std::vector<double> e(n);
            double mean = 0;
            for (int i = edge; i < n - edge; ++i)
                mean += (e[i] = std::abs(s[i]));
            mean /= (n - 2 * edge);
            for (auto &v : e)
                v -= mean;
            env.push_back(std::move(e));
        }
        double best = -1;
        for (int b = 0; b < 5; ++b)
            for (int c = b + 1; c < 5; ++c)
                for (int lag = -3; lag <= 3; ++lag)
                {
                    double xy = 0, xx = 0, yy = 0;
                    for (int i = edge + 4; i < n - edge - 4; ++i)
                    {
                        double u = env[b][i], v = env[c][i + lag];
                        xy += u * v;
                        xx += u * u;
                        yy += v * v;
                    }
                    if (xx > 1e-16 && yy > 1e-16)
                        best = std::max(best, xy / std::sqrt(xx * yy));
                }
        if (best >= 0)
            scores.push_back(std::clamp(best, 0.0, 1.0));
    }
    if (scores.empty())
        return -1;
    std::sort(scores.begin(), scores.end());
    return scores[scores.size() / 2];
}
// Plain YIN on one window, 60-1000 Hz. Cheap enough to run every 25 ms while recording.
LivePitch QuickPitch(const double *x, size_t n, int rate)
{
    LivePitch out;
    if (!x || n < 64 || rate < 8000)
        return out;
    double mean = 0, energy = 0;
    for (size_t i = 0; i < n; ++i)
        mean += x[i];
    mean /= n;
    for (size_t i = 0; i < n; ++i)
        energy += (x[i] - mean) * (x[i] - mean);
    double rms = std::sqrt(energy / n);
    out.db = 20 * std::log10(std::max(1e-6, rms));
    if (rms < 1e-4)
        return out;
    int minlag = std::max(2, rate / 1000), maxlag = std::min(rate / 60, int(n / 2) - 1);
    if (maxlag <= minlag + 2)
        return out;
    int w = int(n) - maxlag - 1;
    std::vector<double> d(maxlag + 2, 1.0);
    double sum = 0;
    for (int lag = 1; lag <= maxlag + 1; ++lag)
    {
        double s = 0;
        for (int j = 0; j < w; ++j)
        {
            double diff = x[j] - x[j + lag];
            s += diff * diff;
        }
        sum += s;
        d[lag] = sum > 0 ? s * lag / sum : 1;
    }
    int tau = 0;
    for (int lag = minlag; lag < maxlag; ++lag)
        if (d[lag] < 0.2)
        {
            while (lag + 1 < maxlag && d[lag + 1] < d[lag])
                ++lag;
            tau = lag;
            break;
        }
    if (!tau)
    {
        double best = 0.45;
        for (int lag = minlag; lag < maxlag; ++lag)
            if (d[lag] < best && d[lag] <= d[lag - 1] && d[lag] <= d[lag + 1])
            {
                best = d[lag];
                tau = lag;
            }
    }
    if (!tau)
        return out;
    double den = d[tau - 1] - 2 * d[tau] + d[tau + 1];
    double offset = std::abs(den) > 1e-12 ? std::clamp(0.5 * (d[tau - 1] - d[tau + 1]) / den, -0.5, 0.5) : 0;
    double xx = 0, yy = 0, xy = 0;
    for (int j = 0; j < w; ++j)
    {
        double u = x[j] - mean, v = x[j + tau] - mean;
        xx += u * u;
        yy += v * v;
        xy += u * v;
    }
    out.hz = rate / (tau + offset);
    out.clarity = xx * yy > 1e-24 ? std::clamp(xy / std::sqrt(xx * yy), 0.0, 1.0) : 0;
    return out;
}
Result Analyze(const Audio &audio, double begin, double end, const std::atomic_bool *cancel)
{
    Result out;
    out.begin = begin;
    out.end = end;
    if (audio.rate < 8000 || end - begin < 0.04 || begin < 0 ||
        end > double(audio.samples.size()) / audio.rate + 1e-6)
        return out;
    auto x = Resample(audio, begin, end, 10000, cancel);
    if (Stop(cancel))
        return out;
    double dc = std::accumulate(x.begin(), x.end(), 0.0) / x.size();
    for (auto &v : x)
        v -= dc;
    double energy = 0;
    for (double v : x)
        energy += v * v;
    out.rmsDb = 10 * std::log10(std::max(1e-12, energy / x.size()));
    size_t clips = 0;
    for (size_t i = size_t(begin * audio.rate); i < std::min(audio.samples.size(), size_t(end * audio.rate));
         ++i)
        if (std::abs(audio.samples[i]) >= 0.999)
            ++clips;
    out.clipped = 100.0 * clips / ((end - begin) * audio.rate);
    const int n = std::min(800, int(x.size())), hop = 100, minlag = 10;
    const int maxlag = std::min(251, n / 2 - 1);
    double peak = 0;
    for (auto v : x)
        peak = std::max(peak, std::abs(v));
    // Normalize only the analysis copy: digital level and clipping above stay unchanged.
    if (peak > 1e-12)
        for (auto &v : x)
            v /= peak;
    std::vector<double> periods, amps;
    double previousPulse = -10000;
    int previousFrame = -2;
    for (int start = 0, frame = 0; start + n <= int(x.size()); start += hop, ++frame)
    {
        if (Stop(cancel))
            return out;
        double rms = 0, frameMean = 0;
        for (int i = 0; i < n; ++i)
            frameMean += x[start + i];
        frameMean /= n;
        for (int i = 0; i < n; ++i)
            rms += (x[start + i] - frameMean) * (x[start + i] - frameMean);
        rms = std::sqrt(rms / n);
        double hz = 0, confidence = 0, periodicCorrelation = -1;
        std::vector<double> d(maxlag + 1), correlation(maxlag + 1);
        if (peak > 1e-12 && rms > 0.0001)
        {
            double sum = 0;
            for (int lag = 1; lag <= maxlag; ++lag)
            {
                double xx = 0, yy = 0, xy = 0;
                for (int j = 0; j < n - maxlag; ++j)
                {
                    double u = x[start + j] - frameMean, v = x[start + j + lag] - frameMean;
                    d[lag] += (u - v) * (u - v);
                    xx += u * u;
                    yy += v * v;
                    xy += u * v;
                }
                correlation[lag] = xx * yy > 1e-24 ? xy / std::sqrt(xx * yy) : 0;
                sum += d[lag];
                d[lag] = sum ? d[lag] * lag / sum : 1;
            }
            int tau = 0;
            for (int lag = minlag; lag < maxlag; ++lag)
                if (d[lag] < 0.15)
                {
                    while (lag + 1 < maxlag && d[lag + 1] < d[lag])
                        ++lag;
                    tau = lag;
                    break;
                }
            bool fallback = false;
            if (!tau)
            {
                // Relaxed YIN, still requiring a correlated delayed waveform.
                double best = 0.55;
                for (int lag = minlag; lag < maxlag; ++lag)
                    if (d[lag] < best && d[lag] <= d[lag - 1] && d[lag] <= d[lag + 1] &&
                        correlation[lag] >= 0.5)
                    {
                        tau = lag;
                        best = d[lag];
                    }
                if (tau)
                {
                    for (int lag = minlag; lag < tau; ++lag)
                        if (d[lag] <= best + 0.12 && d[lag] <= d[lag - 1] && d[lag] <= d[lag + 1] &&
                            correlation[lag] >= 0.5)
                        {
                            tau = lag;
                            break;
                        }
                }
                fallback = tau != 0;
            }
            bool autocorrelation = false;
            if (!tau)
            {
                double best = 0.55;
                for (int lag = minlag; lag < maxlag; ++lag)
                    if (correlation[lag] > best && correlation[lag] >= correlation[lag - 1] &&
                        correlation[lag] >= correlation[lag + 1])
                    {
                        tau = lag;
                        best = correlation[lag];
                    }
                fallback = autocorrelation = tau != 0;
            }
            if (tau)
            {
                const auto &curve = autocorrelation ? correlation : d;
                double den = curve[tau - 1] - 2 * curve[tau] + curve[tau + 1];
                double offset = std::abs(den) > 1e-12 ? 0.5 * (curve[tau - 1] - curve[tau + 1]) / den : 0;
                hz = 10000 / std::clamp(tau + offset, 10.0, 250.0);
                confidence = std::clamp(autocorrelation ? correlation[tau] : 1 - d[tau], 0.0, 1.0);
                // Pitch-locked normalized correlation estimates the periodic fraction.
                // Interpolate at the selected fractional period, without choosing
                // a separate maximum that could switch to an unrelated harmonic.
                double corrOffset = std::clamp(10000 / hz - tau, -0.5, 0.5);
                double interpolated =
                    correlation[tau] + 0.5 * corrOffset * (correlation[tau + 1] - correlation[tau - 1]) +
                    0.5 * corrOffset * corrOffset *
                        (correlation[tau - 1] - 2 * correlation[tau] + correlation[tau + 1]);
                periodicCorrelation = std::clamp(interpolated, 0.000001, 0.99999);
                if (fallback)
                    ++out.fallbackFrames;
            }
        }
        out.frames.push_back({begin + (start + n / 2.0) / 10000, hz, confidence, periodicCorrelation,
                              20 * std::log10(std::max(1e-6, rms * std::max(peak, 1e-12)))});
        if (!hz)
        {
            previousPulse = -10000;
            previousFrame = -2;
            continue;
        }
        double period = 10000 / hz;
        int left = previousFrame != frame - 1 ? start : start + n / 2 - hop / 2;
        int right = start + n + hop > int(x.size()) ? start + n : start + n / 2 + hop / 2;
        // Track one positive peak per predicted period, only through adjacent voiced frames.
        if (previousFrame != frame - 1)
            previousPulse = -10000;
        for (int pos = left; pos < right;)
        {
            double expected = previousPulse < -100 ? pos + period / 2 : previousPulse + period;
            if (expected >= right + period * 0.3)
                break;
            double radius = previousPulse < -100 ? period * 0.5 : period * 0.3;
            int lo = std::max(1, int(expected - radius)),
                hi = std::min(int(x.size()) - 2, int(expected + radius));
            if (lo > hi)
                break;
            int k = lo;
            for (int j = lo + 1; j <= hi; ++j)
                if (x[j] > x[k])
                    k = j;
            if (k <= 0 || k == lo || k == hi)
            {
                pos = std::max(pos + 1, int(expected + period / 2));
                previousPulse = -10000;
                continue;
            }
            double den = x[k - 1] - 2 * x[k] + x[k + 1];
            double pulse = k + (std::abs(den) > 1e-12 ? 0.5 * (x[k - 1] - x[k + 1]) / den : 0);
            if (previousPulse >= 0)
            {
                double t = pulse - previousPulse;
                if (t > period * 0.55 && t < period * 1.7)
                {
                    double low = 1, high = -1;
                    for (int j = int(previousPulse); j <= k; ++j)
                    {
                        low = std::min(low, x[j]);
                        high = std::max(high, x[j]);
                    }
                    periods.push_back(t / 10000);
                    amps.push_back(high - low);
                }
                else
                {
                    periods.push_back(-1);
                    amps.push_back(-1);
                }
            }
            else
            {
                periods.push_back(-1);
                amps.push_back(-1);
            }
            previousPulse = pulse;
            pos = std::max(pos + 1, k + int(period * 0.6));
        }
        previousFrame = frame;
    }
    std::vector<double> f;
    for (auto p : out.frames)
        if (p.hz)
            f.push_back(p.hz);
    out.voiced = out.frames.empty() ? 0 : 100.0 * f.size() / out.frames.size();
    if (!f.empty())
    {
        out.mean = std::accumulate(f.begin(), f.end(), 0.0) / f.size();
        out.minimum = *std::min_element(f.begin(), f.end());
        out.maximum = *std::max_element(f.begin(), f.end());
        for (auto v : f)
            out.deviation += (v - out.mean) * (v - out.mean);
        out.deviation = std::sqrt(out.deviation / f.size());
    }
    double td = 0, ad = 0, ts = 0, as = 0;
    for (size_t i = 0; i < periods.size(); ++i)
    {
        if (periods[i] > 0)
            ++out.cycles;
        if (!i || periods[i] <= 0 || periods[i - 1] <= 0)
            continue;
        if (std::max(periods[i], periods[i - 1]) / std::min(periods[i], periods[i - 1]) > 1.6)
            continue;
        td += std::abs(periods[i] - periods[i - 1]);
        ts += (periods[i] + periods[i - 1]) / 2;
        ++out.periodPairs;
        if (std::min(amps[i], amps[i - 1]) > 1e-12 &&
            std::max(amps[i], amps[i - 1]) / std::min(amps[i], amps[i - 1]) <= 5)
        {
            ad += std::abs(amps[i] - amps[i - 1]);
            as += (amps[i] + amps[i - 1]) / 2;
            ++out.amplitudePairs;
        }
    }
    out.pairs = std::min(out.periodPairs, out.amplitudePairs);
    if (out.periodPairs && ts > 0)
        out.jitter = 100 * td / ts;
    if (out.amplitudePairs && as > 0)
        out.shimmer = 100 * ad / as;
    double confidenceSum = 0;
    int voicedCount = 0;
    for (auto frame : out.frames)
        if (frame.hz > 0)
        {
            confidenceSum += frame.confidence;
            ++voicedCount;
        }
    out.confidence = voicedCount ? confidenceSum / voicedCount : 0;
    std::vector<double> harmonicity;
    for (auto frame : out.frames)
        if (frame.hz > 0 && frame.periodicCorrelation > 0)
            harmonicity.push_back(10 *
                                  std::log10(frame.periodicCorrelation / (1 - frame.periodicCorrelation)));
    if (!harmonicity.empty())
    {
        std::sort(harmonicity.begin(), harmonicity.end());
        size_t mid = harmonicity.size() / 2;
        out.hnrDb = harmonicity.size() % 2 ? harmonicity[mid] : (harmonicity[mid - 1] + harmonicity[mid]) / 2;
        out.hasHnr = true;
    }
    // GNE does not require a pitch track; noise can be analysed independently.
    if (peak > 1e-12)
        out.gne = GNE(x, cancel);
    return out;
}
static uint16_t U16(const std::vector<uint8_t> &b, size_t i)
{
    return uint16_t(b[i] | b[i + 1] << 8);
}
static uint32_t U32(const std::vector<uint8_t> &b, size_t i)
{
    return uint32_t(b[i]) | uint32_t(b[i + 1]) << 8 | uint32_t(b[i + 2]) << 16 | uint32_t(b[i + 3]) << 24;
}
Audio LoadWave(const std::wstring &path)
{
    std::ifstream file(std::filesystem::path(path), std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error(
            "Не удалось открыть WAV. Проверьте, существует ли файл и доступен ли он для чтения.");
    auto length = file.tellg();
    if (length < 44 || length > 100 * 1024 * 1024)
        throw std::runtime_error("Размер WAV должен быть от 44 байт до 100 МБ.");
    std::vector<uint8_t> b(static_cast<size_t>(length));
    file.seekg(0);
    if (!file.read((char *)b.data(), b.size()))
        throw std::runtime_error("Не удалось полностью прочитать WAV.");
    if (std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4) ||
        uint64_t(U32(b, 4)) + 8 > b.size())
        throw std::runtime_error("Файл не является корректным RIFF/WAV или его содержимое обрезано.");
    size_t data = 0, bytes = 0;
    int format = 0, channels = 0, rate = 0, bits = 0, align = 0;
    bool foundFormat = false;
    size_t limit = uint64_t(U32(b, 4)) + 8;
    for (size_t p = 12; p + 8 <= limit;)
    {
        size_t size = U32(b, p + 4), v = p + 8;
        if (size > limit - v)
            throw std::runtime_error("Повреждён WAV: блок данных обрезан.");
        if (!std::memcmp(b.data() + p, "fmt ", 4))
        {
            if (size < 16 || foundFormat)
                throw std::runtime_error("Повреждён WAV: неверный или повторный заголовок формата.");
            foundFormat = true;
            format = U16(b, v);
            channels = U16(b, v + 2);
            rate = U32(b, v + 4);
            align = U16(b, v + 12);
            bits = U16(b, v + 14);
            if (format == 0xfffe)
            {
                if (size < 40 || U16(b, v + 16) < 22 || U16(b, v + 16) > size - 18)
                    throw std::runtime_error("Повреждён расширенный заголовок WAV.");
                static const uint8_t guidTail[] = {0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71};
                uint32_t subtype = U32(b, v + 24);
                if (std::memcmp(b.data() + v + 28, guidTail, sizeof(guidTail)) ||
                    (subtype != 1 && subtype != 3))
                    throw std::runtime_error("Этот WAV использует неподдерживаемый кодек. Экспортируйте его "
                                             "как WAV PCM или IEEE Float.");
                format = int(subtype);
                int valid = U16(b, v + 18);
                if (valid > bits || (format == 3 && valid != 0 && valid != bits))
                    throw std::runtime_error("Повреждён WAV: неверное число значащих битов.");
            }
        }
        if (!std::memcmp(b.data() + p, "data", 4))
        {
            if (data)
                throw std::runtime_error(
                    "WAV содержит несколько блоков звука. Экспортируйте дорожку в один WAV.");
            data = v;
            bytes = size;
        }
        p = v + size + (size & 1);
    }
    if (!foundFormat || !data || !bytes)
        throw std::runtime_error("В WAV отсутствует заголовок формата или звуковая дорожка.");
    if (format != 1 && format != 3)
        throw std::runtime_error("Сжатый WAV не поддерживается (кодек " + std::to_string(format) +
                                 "). Экспортируйте файл как WAV PCM или IEEE Float.");
    if ((format == 1 && bits != 8 && bits != 16 && bits != 24 && bits != 32) ||
        (format == 3 && bits != 32 && bits != 64))
        throw std::runtime_error("Поддерживаются WAV PCM 8/16/24/32 бит и IEEE Float 32/64 бит.");
    if (channels < 1 || channels > 8 || rate < 8000 || rate > 192000)
        throw std::runtime_error("Поддерживаются WAV с 1–8 каналами и частотой дискретизации 8–192 кГц.");
    int sampleBytes = bits / 8;
    if (align != channels * sampleBytes || bytes % align)
        throw std::runtime_error("Повреждён WAV: размер звуковых данных не соответствует формату отсчётов.");
    size_t frames = bytes / align;
    if (double(frames) / rate > 120)
        throw std::runtime_error("Дорожка длиннее 120 секунд. Сначала обрежьте нужный фрагмент.");
    Audio a;
    a.rate = rate;
    a.samples.resize(frames);
    for (size_t i = 0; i < frames; ++i)
    {
        double sum = 0;
        for (int c = 0; c < channels; ++c)
        {
            size_t pos = data + i * align + c * sampleBytes;
            double sample = 0;
            if (format == 3)
            {
                if (bits == 32)
                {
                    float value;
                    std::memcpy(&value, b.data() + pos, sizeof(value));
                    sample = value;
                }
                else
                    std::memcpy(&sample, b.data() + pos, sizeof(sample));
                if (!std::isfinite(sample))
                    throw std::runtime_error(
                        "Повреждён WAV: обнаружены недопустимые отсчёты NaN или Infinity.");
                // Float WAV may exceed full scale; retain that as saturation, not wrap-around.
                sample = std::clamp(sample, -1.0, 1.0);
            }
            else if (bits == 8)
                sample = (int(b[pos]) - 128) / 128.0;
            else
            {
                uint32_t raw = 0;
                for (int j = 0; j < sampleBytes; ++j)
                    raw |= uint32_t(b[pos + j]) << (8 * j);
                int64_t value = raw;
                if (raw & (uint32_t(1) << (bits - 1)))
                    value -= int64_t(1) << bits;
                sample = double(value) / double(int64_t(1) << (bits - 1));
            }
            sum += sample;
        }
        a.samples[i] = sum / channels;
    }
    return a;
}
void SaveWave(const Audio &a, const std::wstring &path)
{
    std::ofstream f(std::filesystem::path(path), std::ios::binary);
    if (!f)
        throw std::runtime_error("Не удалось создать WAV. Проверьте путь и права на запись.");
    auto w16 = [&](uint16_t v) {
        char b[2] = {char(v), char(v >> 8)};
        f.write(b, 2);
    };
    auto w32 = [&](uint32_t v) {
        char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)};
        f.write(b, 4);
    };
    uint32_t bytes = uint32_t(a.samples.size() * 2);
    f.write("RIFF", 4);
    w32(36 + bytes);
    f.write("WAVEfmt ", 8);
    w32(16);
    w16(1);
    w16(1);
    w32(a.rate);
    w32(a.rate * 2);
    w16(2);
    w16(16);
    f.write("data", 4);
    w32(bytes);
    for (double v : a.samples)
        w16(uint16_t(int16_t(std::clamp(v, -1.0, 32767.0 / 32768) * 32768)));
    if (!f)
        throw std::runtime_error("Не удалось сохранить WAV полностью. Проверьте свободное место на диске.");
}
} // namespace voice
