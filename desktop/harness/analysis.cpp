#include "analysis.h"

#include <algorithm>
#include <cmath>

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

StereoBuffer BandPass(const StereoBuffer& b, int sample_rate, double centre_hz)
{
    const double kPi   = 3.14159265358979323846;
    const double w     = 2.0 * kPi * centre_hz / sample_rate;
    const double alpha = std::sin(w) / (2.0 * 1.41);
    const double a0 = 1.0 + alpha, a1 = -2.0 * std::cos(w), a2 = 1.0 - alpha;
    StereoBuffer out;
    out.Resize(b.Frames());
    for(int c = 0; c < 2; c++)
    {
        const auto& x = c == 0 ? b.l : b.r;
        auto&       y = c == 0 ? out.l : out.r;
        double      x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for(size_t i = 0; i < x.size(); i++)
        {
            const double v = (alpha * x[i] - alpha * x2 - a1 * y1 - a2 * y2) / a0;
            x2             = x1;
            x1             = x[i];
            y2             = y1;
            y1             = v;
            y[i]           = static_cast<float>(v);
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
} // namespace harness
