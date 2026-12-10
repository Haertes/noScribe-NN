#include "analysis.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace harness
{
EngineBox MakeEngine(int sample_rate)
{
    EngineBox box;
    box.memory.assign(aether::Engine::MemoryFloats(), 0.f);
    box.engine = std::make_unique<aether::Engine>();
    box.engine->Init(static_cast<float>(sample_rate), box.memory.data(), box.memory.size());
    return box;
}

StereoBuffer Run(aether::Engine&     engine,
                 const StereoBuffer& input,
                 size_t              total_frames,
                 const ControlFn&    controls,
                 int                 sample_rate,
                 size_t              block,
                 const std::function<void(double, const aether::Engine&)>& on_block)
{
    StereoBuffer out;
    out.Resize(total_frames);
    std::vector<float> in_l(block), in_r(block);
    aether::Controls   c;
    for(size_t pos = 0; pos < total_frames; pos += block)
    {
        const size_t n = std::min(block, total_frames - pos);
        for(size_t i = 0; i < n; i++)
        {
            const size_t k = pos + i;
            in_l[i]        = k < input.Frames() ? input.l[k] : 0.f;
            in_r[i]        = k < input.Frames() ? input.r[k] : 0.f;
        }
        const double t = static_cast<double>(pos) / sample_rate;
        controls(t, c);
        engine.Process(in_l.data(), in_r.data(), out.l.data() + pos, out.r.data() + pos, n, c);
        if(on_block)
            on_block(t, engine);
    }
    return out;
}

double Rms(const std::vector<float>& x, size_t from, size_t to)
{
    to = std::min(to, x.size());
    if(to <= from)
        return 0.0;
    double s = 0.0;
    for(size_t i = from; i < to; i++)
        s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(to - from));
}

double Peak(const std::vector<float>& x, size_t from, size_t to)
{
    to       = std::min(to, x.size());
    double p = 0.0;
    for(size_t i = from; i < to; i++)
        p = std::max(p, static_cast<double>(std::fabs(x[i])));
    return p;
}

double Mean(const std::vector<float>& x, size_t from, size_t to)
{
    to = std::min(to, x.size());
    if(to <= from)
        return 0.0;
    double s = 0.0;
    for(size_t i = from; i < to; i++)
        s += x[i];
    return s / static_cast<double>(to - from);
}

double Correlation(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{
    to = std::min({to, a.size(), b.size()});
    double sab = 0, saa = 0, sbb = 0;
    for(size_t i = from; i < to; i++)
    {
        sab += static_cast<double>(a[i]) * b[i];
        saa += static_cast<double>(a[i]) * a[i];
        sbb += static_cast<double>(b[i]) * b[i];
    }
    if(saa <= 0 || sbb <= 0)
        return 0.0;
    return sab / std::sqrt(saa * sbb);
}

bool AllFinite(const StereoBuffer& b)
{
    for(size_t i = 0; i < b.Frames(); i++)
        if(!std::isfinite(b.l[i]) || !std::isfinite(b.r[i]))
            return false;
    return true;
}

double ToDb(double lin)
{
    return 20.0 * std::log10(std::max(lin, 1e-30));
}

std::vector<double> EnergyDecayCurve(const StereoBuffer& b, size_t from)
{
    const size_t        n = b.Frames() > from ? b.Frames() - from : 0;
    std::vector<double> edc(n);
    double              acc = 0.0;
    for(size_t i = n; i-- > 0;)
    {
        const double l = b.l[from + i], r = b.r[from + i];
        acc += l * l + r * r;
        edc[i] = acc;
    }
    const double e0 = n > 0 ? edc[0] : 1.0;
    for(auto& e : edc)
        e = 10.0 * std::log10(std::max(e / e0, 1e-30));
    return edc;
}

double T60FromEdc(const std::vector<double>& edc, int sample_rate, double hi_db, double lo_db)
{
    size_t i0 = 0;
    while(i0 < edc.size() && edc[i0] > hi_db)
        i0++;
    size_t i1 = i0;
    while(i1 < edc.size() && edc[i1] > lo_db)
        i1++;
    if(i1 >= edc.size() || i1 <= i0 + 2)
        return -1.0;
    // Least-squares line through the EDC between i0 and i1.
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    const double cnt = static_cast<double>(i1 - i0);
    for(size_t i = i0; i < i1; i++)
    {
        const double x = static_cast<double>(i) / sample_rate;
        sx += x;
        sy += edc[i];
        sxx += x * x;
        sxy += x * edc[i];
    }
    const double slope = (cnt * sxy - sx * sy) / (cnt * sxx - sx * sx); // dB/s
    if(slope >= 0)
        return -1.0;
    return -60.0 / slope;
}

namespace
{
// RBJ biquad, Butterworth Q, double precision, direct form I.
struct Biquad
{
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    static Biquad Make(bool highpass, double hz, int sample_rate)
    {
        const double kPi   = 3.14159265358979323846;
        const double w     = 2.0 * kPi * hz / sample_rate;
        const double alpha = std::sin(w) / (2.0 * 0.70710678);
        const double cw    = std::cos(w);
        const double a0    = 1.0 + alpha;
        Biquad       q;
        if(highpass)
        {
            q.b0 = (1.0 + cw) / 2.0 / a0;
            q.b1 = -(1.0 + cw) / a0;
        }
        else
        {
            q.b0 = (1.0 - cw) / 2.0 / a0;
            q.b1 = (1.0 - cw) / a0;
        }
        q.b2 = q.b0;
        q.a1 = -2.0 * cw / a0;
        q.a2 = (1.0 - alpha) / a0;
        return q;
    }

    double Process(double x)
    {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2             = x1;
        x1             = x;
        y2             = y1;
        y1             = y;
        return y;
    }
};
} // namespace

StereoBuffer BandPass(const StereoBuffer& b, int sample_rate, double centre_hz)
{
    // One octave: band edges fc / sqrt2 and fc * sqrt2, three Butterworth
    // high-pass and three low-pass sections (36 dB/octave skirts), so a much
    // louder neighbouring band cannot dominate a decaying one.
    const double lo = centre_hz / 1.41421356, hi = centre_hz * 1.41421356;
    StereoBuffer out;
    out.Resize(b.Frames());
    for(int c = 0; c < 2; c++)
    {
        const auto& x = c == 0 ? b.l : b.r;
        auto&       y = c == 0 ? out.l : out.r;
        Biquad      f[6];
        for(int k = 0; k < 3; k++)
        {
            f[k]     = Biquad::Make(true, lo, sample_rate);
            f[k + 3] = Biquad::Make(false, hi, sample_rate);
        }
        for(size_t i = 0; i < x.size(); i++)
        {
            double v = x[i];
            for(auto& q : f)
                v = q.Process(v);
            y[i] = static_cast<float>(v);
        }
    }
    return out;
}

double MaxHfBurstDb(const std::vector<float>& x, int sample_rate, size_t from, size_t to, double hp_hz)
{
    to = std::min(to, x.size());
    if(to <= from + 16)
        return -300.0;
    // 4th-order highpass: two cascaded RBJ biquads (Butterworth Qs).
    const double kPi = 3.14159265358979323846;
    std::vector<double> y(x.begin() + static_cast<long>(from), x.begin() + static_cast<long>(to));
    for(double q : {0.5412, 1.3066})
    {
        const double w = 2.0 * kPi * hp_hz / sample_rate, alpha = std::sin(w) / (2.0 * q);
        const double cw = std::cos(w);
        const double b0 = (1 + cw) / 2, b1 = -(1 + cw), b2 = (1 + cw) / 2;
        const double a0 = 1 + alpha, a1 = -2 * cw, a2 = 1 - alpha;
        double       x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for(auto& v : y)
        {
            const double o = (b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
            x2             = x1;
            x1             = v;
            y2             = y1;
            y1             = o;
            v              = o;
        }
    }
    double total = 0.0;
    for(size_t i = from; i < to; i++)
        total += static_cast<double>(x[i]) * x[i];
    total /= static_cast<double>(to - from);
    const size_t win   = static_cast<size_t>(0.005 * sample_rate);
    double       worst = 0.0;
    // Skip the filter's start-up transient.
    for(size_t i = win; i + win <= y.size(); i += win / 2)
    {
        double e = 0.0;
        for(size_t k = i; k < i + win; k++)
            e += y[k] * y[k];
        worst = std::max(worst, e / static_cast<double>(win));
    }
    return 10.0 * std::log10(std::max(worst, 1e-30) / std::max(total, 1e-30));
}

double MaxClickScore(const std::vector<float>& x, int sample_rate, size_t from, size_t to)
{
    to = std::min(to, x.size());
    if(to < from + 8)
        return 0.0;
    std::vector<double> d2(to - from, 0.0);
    for(size_t i = from + 2; i < to; i++)
        d2[i - from] = static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2];
    const size_t half = static_cast<size_t>(0.010 * sample_rate);
    // Prefix sums of d2^2 for the local RMS.
    std::vector<double> ps(d2.size() + 1, 0.0);
    for(size_t i = 0; i < d2.size(); i++)
        ps[i + 1] = ps[i] + d2[i] * d2[i];
    double worst = 0.0;
    for(size_t i = half; i + half < d2.size(); i++)
    {
        const double e   = ps[i + half] - ps[i - half];
        const double rms = std::sqrt(e / static_cast<double>(2 * half));
        if(rms < 1e-7)
            continue; // silence
        worst = std::max(worst, std::fabs(d2[i]) / rms);
    }
    return worst;
}

double BandT60(const StereoBuffer& ir, int sample_rate, size_t from, double centre_hz)
{
    const StereoBuffer band = BandPass(ir, sample_rate, centre_hz);
    return T60FromEdc(EnergyDecayCurve(band, from), sample_rate);
}

double MixingTime(const std::vector<float>& x, int sample_rate, double threshold, double window_s)
{
    // Normalised echo density (Abel & Huang): share of samples in a window
    // whose magnitude exceeds the window's standard deviation, divided by the
    // share expected for Gaussian noise (erfc(1/sqrt(2)) = 0.3173).
    const size_t win = static_cast<size_t>(window_s * sample_rate);
    const size_t hop = static_cast<size_t>(0.001 * sample_rate);
    size_t       onset = 0;
    while(onset < x.size() && std::fabs(x[onset]) < 1e-9f)
        onset++;
    for(size_t start = onset; start + win <= x.size(); start += hop)
    {
        double sum2 = 0.0;
        for(size_t i = start; i < start + win; i++)
            sum2 += static_cast<double>(x[i]) * x[i];
        const double sigma = std::sqrt(sum2 / static_cast<double>(win));
        if(sigma <= 0.0)
            continue;
        size_t above = 0;
        for(size_t i = start; i < start + win; i++)
            above += std::fabs(x[i]) > sigma ? 1u : 0u;
        const double ned = static_cast<double>(above) / static_cast<double>(win) / 0.3173;
        if(ned >= threshold)
            return static_cast<double>(start + win / 2 - onset) / sample_rate;
    }
    return -1.0;
}

namespace
{
// In-place iterative radix-2 FFT (n must be a power of two).
void Fft(std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for(size_t i = 1, j = 0; i < n; i++)
    {
        size_t bit = n >> 1;
        for(; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if(i < j)
            std::swap(a[i], a[j]);
    }
    for(size_t len = 2; len <= n; len <<= 1)
    {
        const double               ang = -2.0 * 3.14159265358979323846 / static_cast<double>(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for(size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for(size_t k = 0; k < len / 2; k++)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k]           = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}
} // namespace

RingingStats Ringing(const std::vector<float>& ir, int sample_rate, double lo_hz, double hi_hz)
{
    constexpr size_t kN = 4096, kHop = 1024;
    std::vector<double> win(kN);
    for(size_t i = 0; i < kN; i++)
        win[i] = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * static_cast<double>(i) / kN);
    const size_t b0 = static_cast<size_t>(lo_hz * kN / sample_rate);
    const size_t b1 = static_cast<size_t>(hi_hz * kN / sample_rate);
    std::vector<std::vector<double>> level; // [frame][bin - b0] in dB
    std::vector<std::complex<double>> buf(kN);
    for(size_t start = 0; start + kN <= ir.size(); start += kHop)
    {
        for(size_t i = 0; i < kN; i++)
            buf[i] = std::complex<double>(ir[start + i] * win[i], 0.0);
        Fft(buf);
        std::vector<double> row(b1 - b0);
        for(size_t b = b0; b < b1; b++)
            row[b - b0] = 10.0 * std::log10(std::norm(buf[b]) + 1e-30);
        level.push_back(std::move(row));
    }
    const double dt = static_cast<double>(kHop) / sample_rate;
    std::vector<double> t60(b1 - b0, NAN);
    for(size_t b = 0; b < b1 - b0; b++)
    {
        size_t pk = 0;
        for(size_t f = 1; f < level.size(); f++)
            if(level[f][b] > level[pk][b])
                pk = f;
        const double top = level[pk][b];
        double       sx = 0, sy = 0, sxx = 0, sxy = 0;
        int          cnt = 0;
        for(size_t f = pk; f < level.size(); f++)
        {
            const double v = level[f][b];
            if(v < top - 5.0 && v > top - 35.0)
            {
                const double x = static_cast<double>(f) * dt;
                sx += x;
                sy += v;
                sxx += x * x;
                sxy += x * v;
                cnt++;
            }
        }
        if(cnt < 4)
            continue;
        const double slope = (cnt * sxy - sx * sy) / (cnt * sxx - sx * sx);
        if(slope < 0.0)
            t60[b] = -60.0 / slope;
    }
    // Each bin against the median of its 1/3 octave.
    std::vector<double> ratios;
    for(size_t b = 0; b < t60.size(); b++)
    {
        if(!std::isfinite(t60[b]))
            continue;
        const double fc = static_cast<double>(b + b0) * sample_rate / kN;
        std::vector<double> near;
        for(size_t k = 0; k < t60.size(); k++)
        {
            const double f = static_cast<double>(k + b0) * sample_rate / kN;
            if(std::isfinite(t60[k]) && f > fc / 1.12246 && f < fc * 1.12246)
                near.push_back(t60[k]);
        }
        std::nth_element(near.begin(), near.begin() + static_cast<long>(near.size() / 2), near.end());
        ratios.push_back(t60[b] / near[near.size() / 2]);
    }
    RingingStats st;
    if(ratios.empty())
        return st;
    std::sort(ratios.begin(), ratios.end());
    st.p99 = ratios[static_cast<size_t>(0.99 * static_cast<double>(ratios.size() - 1))];
    size_t over = 0;
    for(double r : ratios)
        over += r > 1.3 ? 1u : 0u;
    st.share_over_1_3 = static_cast<double>(over) / static_cast<double>(ratios.size());
    return st;
}

double TailPeakinessDb(const std::vector<float>& x, int sample_rate, size_t from, size_t to, double lo_hz,
                       double hi_hz)
{
    constexpr size_t kN = 4096, kHop = 1024;
    to = std::min(to, x.size());
    std::vector<double> win(kN);
    for(size_t i = 0; i < kN; i++)
        win[i] = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * static_cast<double>(i) / kN);
    const size_t b0 = static_cast<size_t>(lo_hz * kN / sample_rate);
    const size_t b1 = static_cast<size_t>(hi_hz * kN / sample_rate);
    std::vector<double>               psd(b1 - b0, 0.0);
    std::vector<std::complex<double>> buf(kN);
    for(size_t start = from; start + kN <= to; start += kHop)
    {
        // Each frame normalised to unit power, so the decay does not weight
        // the average towards the start of the range.
        double e = 0.0;
        for(size_t i = 0; i < kN; i++)
        {
            buf[i] = std::complex<double>(x[start + i] * win[i], 0.0);
            e += std::norm(buf[i]);
        }
        if(e <= 1e-30)
            continue;
        Fft(buf);
        for(size_t b = b0; b < b1; b++)
            psd[b - b0] += std::norm(buf[b]) / e;
    }
    std::vector<double> ratios;
    for(size_t b = 0; b < psd.size(); b++)
    {
        const double        fc = static_cast<double>(b + b0) * sample_rate / kN;
        std::vector<double> near;
        for(size_t k = 0; k < psd.size(); k++)
        {
            const double f = static_cast<double>(k + b0) * sample_rate / kN;
            if(f > fc / 1.12246 && f < fc * 1.12246)
                near.push_back(psd[k]);
        }
        std::nth_element(near.begin(), near.begin() + static_cast<long>(near.size() / 2), near.end());
        const double med = near[near.size() / 2];
        if(med > 0.0)
            ratios.push_back(psd[b] / med);
    }
    if(ratios.empty())
        return 0.0;
    std::sort(ratios.begin(), ratios.end());
    return 10.0 * std::log10(ratios[static_cast<size_t>(0.99 * static_cast<double>(ratios.size() - 1))]);
}

double ModeProminenceDb(const StereoBuffer& x, int sample_rate, size_t from, size_t to, double* at_hz)
{
    constexpr size_t n = 16384, hop = 4096;
    const double     kPi = 3.14159265358979323846;
    std::vector<double> power(n / 2, 0.0), win(n);
    for(size_t i = 0; i < n; i++)
        win[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / n);
    std::vector<std::complex<double>> buf(n);
    for(const auto* ch : {&x.l, &x.r})
    {
        for(size_t s = from; s + n <= to && s + n <= ch->size(); s += hop)
        {
            double e = 0.0;
            for(size_t i = 0; i < n; i++)
            {
                buf[i] = std::complex<double>((*ch)[s + i] * win[i], 0.0);
                e += std::norm(buf[i]);
            }
            if(e < 1e-24)
                continue;
            Fft(buf);
            for(size_t k = 0; k < n / 2; k++)
                power[k] += std::norm(buf[k]) / e;
        }
    }
    const auto hz = [&](size_t k) { return static_cast<double>(k) * sample_rate / n; };
    std::vector<size_t> peak;
    std::vector<double> db;
    for(size_t k = 2; k + 2 < n / 2; k++)
    {
        if(power[k] > power[k - 1] && power[k] >= power[k + 1] && power[k] > power[k - 2] && power[k] >= power[k + 2])
        {
            peak.push_back(k);
            db.push_back(10.0 * std::log10(power[k] + 1e-30));
        }
    }
    double top = -1e9;
    for(size_t i = 0; i < peak.size(); i++)
        if(hz(peak[i]) >= 50.0 && hz(peak[i]) <= 12000.0)
            top = std::max(top, db[i]);
    double best = 0.0, best_hz = 0.0;
    std::vector<double> near;
    for(size_t i = 0; i < peak.size(); i++)
    {
        const double f = hz(peak[i]);
        if(f < 50.0 || f > 12000.0 || db[i] < top - 30.0)
            continue;
        near.clear();
        for(size_t j = 0; j < peak.size(); j++)
        {
            const double r = hz(peak[j]) / f;
            if(j != i && r > 0.70710678 && r < 1.41421356)
                near.push_back(db[j]);
        }
        if(near.size() < 4)
            continue;
        std::nth_element(near.begin(), near.begin() + near.size() / 2, near.end());
        const double e = db[i] - near[near.size() / 2];
        if(e > best)
        {
            best    = e;
            best_hz = f;
        }
    }
    if(at_hz != nullptr)
        *at_hz = best_hz;
    return best;
}

double DominantToneShare(const std::vector<float>& x, int sample_rate, size_t from)
{
    (void)sample_rate;
    constexpr size_t n   = size_t{1} << 16;
    const double     kPi = 3.14159265358979323846;
    if(x.size() < from + n)
        return 0.0;
    std::vector<std::complex<double>> buf(n);
    for(size_t i = 0; i < n; i++)
        buf[i] = (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / n)) * x[from + i];
    Fft(buf);
    double total = 0.0;
    size_t strongest = 10;
    for(size_t k = 10; k < n / 2; k++)
    {
        total += std::norm(buf[k]);
        if(std::norm(buf[k]) > std::norm(buf[strongest]))
            strongest = k;
    }
    double near = 0.0;
    for(size_t k = strongest - 4; k <= strongest + 4 && k < n / 2; k++)
        near += std::norm(buf[k]);
    return total > 0.0 ? near / total : 0.0;
}

ToneSpectrum AnalyzeTone(const std::vector<float>& x, int sample_rate, size_t from, double hz,
                         double tol_hz)
{
    constexpr size_t n   = size_t{1} << 17;
    const double     kPi = 3.14159265358979323846;
    ToneSpectrum     r{};
    if(x.size() < from + n)
        return r;
    std::vector<std::complex<double>> buf(n);
    for(size_t i = 0; i < n; i++)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / n);
        buf[i]         = w * x[from + i];
    }
    Fft(buf);
    double       fund = 0.0, harm = 0.0, other = 0.0, other_audible = 0.0, h[6] = {};
    const double nyq  = 0.5 * sample_rate;
    for(size_t k = 1; k < n / 2; k++)
    {
        const double f = static_cast<double>(k) * sample_rate / n;
        if(f < 20.0)
            continue;
        const double p = std::norm(buf[k]);
        int          m = static_cast<int>(std::lround(f / hz));
        if(m >= 1 && m * hz < nyq && std::fabs(f - m * hz) < tol_hz)
        {
            if(m == 1)
                fund += p;
            else
                harm += p;
            if(m < 6)
                h[m] += p;
        }
        else
        {
            other += p;
            if(f < 20000.0)
                other_audible += p;
        }
    }
    const auto db = [&](double p) { return p > 0.0 && fund > 0.0 ? 10.0 * std::log10(p / fund) : -300.0; };
    // Parseval with a Hann window (sum w^2 = 3n/8): one-sided bin power of a
    // sine with RMS r sums to 3 n^2 r^2 / 16.
    r.fundamental_db = fund > 0.0 ? 10.0 * std::log10(16.0 * fund / (3.0 * n * static_cast<double>(n))) : -300.0;
    for(int m = 2; m < 6; m++)
        r.h[m] = db(h[m]);
    r.harmonics_db = db(harm);
    r.other_db     = db(other);
    r.other_audible_db = db(other_audible);
    return r;
}

} // namespace harness
