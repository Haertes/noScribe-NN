#include "wav.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace harness
{
namespace
{
void Put16(std::vector<uint8_t>& v, uint32_t x)
{
    v.push_back(static_cast<uint8_t>(x & 0xff));
    v.push_back(static_cast<uint8_t>((x >> 8) & 0xff));
}
void Put32(std::vector<uint8_t>& v, uint32_t x)
{
    Put16(v, x & 0xffff);
    Put16(v, x >> 16);
}
uint32_t Get16(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8);
}
uint32_t Get32(const uint8_t* p)
{
    return Get16(p) | (Get16(p + 2) << 16);
}
} // namespace

bool WriteWav24(const std::string& path, const StereoBuffer& buf, int sample_rate)
{
    const uint32_t frames     = static_cast<uint32_t>(buf.Frames());
    const uint32_t data_bytes = frames * 2u * 3u;
    std::vector<uint8_t> out;
    out.reserve(44 + data_bytes);
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    Put32(out, 36 + data_bytes);
    out.insert(out.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    Put32(out, 16);
    Put16(out, 1); // PCM
    Put16(out, 2);
    Put32(out, static_cast<uint32_t>(sample_rate));
    Put32(out, static_cast<uint32_t>(sample_rate) * 6u);
    Put16(out, 6);
    Put16(out, 24);
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    Put32(out, data_bytes);
    for(uint32_t i = 0; i < frames; i++)
    {
        for(int c = 0; c < 2; c++)
        {
            float x = c == 0 ? buf.l[i] : buf.r[i];
            if(!std::isfinite(x))
                x = 0.f;
            x = x > 1.f ? 1.f : (x < -1.f ? -1.f : x);
            const int32_t s = static_cast<int32_t>(std::lrint(x * 8388607.0));
            out.push_back(static_cast<uint8_t>(s & 0xff));
            out.push_back(static_cast<uint8_t>((s >> 8) & 0xff));
            out.push_back(static_cast<uint8_t>((s >> 16) & 0xff));
        }
    }
    FILE* f = std::fopen(path.c_str(), "wb");
    if(f == nullptr)
        return false;
    const bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    std::fclose(f);
    return ok;
}

bool WriteWav16Mono(const std::string& path, const std::vector<float>& x, int sample_rate)
{
    const uint32_t       bytes = static_cast<uint32_t>(x.size() * 2u);
    std::vector<uint8_t> out;
    out.reserve(44 + bytes);
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    Put32(out, 36 + bytes);
    out.insert(out.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    Put32(out, 16);
    Put16(out, 1);
    Put16(out, 1);
    Put32(out, static_cast<uint32_t>(sample_rate));
    Put32(out, static_cast<uint32_t>(sample_rate) * 2u);
    Put16(out, 2);
    Put16(out, 16);
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    Put32(out, bytes);
    for(float v : x)
    {
        v = std::isfinite(v) ? (v > 1.f ? 1.f : (v < -1.f ? -1.f : v)) : 0.f;
        Put16(out, static_cast<uint16_t>(static_cast<int16_t>(std::lrint(v * 32767.0))));
    }
    FILE* f = std::fopen(path.c_str(), "wb");
    if(f == nullptr)
        return false;
    const bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    std::fclose(f);
    return ok;
}

bool ReadWav(const std::string& path, StereoBuffer& buf, int& sample_rate)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if(f == nullptr)
        return false;
    std::vector<uint8_t> d;
    uint8_t              tmp[65536];
    size_t               n;
    while((n = std::fread(tmp, 1, sizeof tmp, f)) > 0)
        d.insert(d.end(), tmp, tmp + n);
    std::fclose(f);
    if(d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0
       || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
        return false;
    uint32_t fmt = 0, channels = 0, bits = 0;
    size_t   pos = 12;
    while(pos + 8 <= d.size())
    {
        const uint32_t size = Get32(d.data() + pos + 4);
        const uint8_t* body = d.data() + pos + 8;
        if(std::memcmp(d.data() + pos, "fmt ", 4) == 0 && pos + 8 + 16 <= d.size())
        {
            fmt         = Get16(body);
            channels    = Get16(body + 2);
            sample_rate = static_cast<int>(Get32(body + 4));
            bits        = Get16(body + 14);
            if(fmt == 0xfffe && size >= 26)
                fmt = Get16(body + 24); // WAVE_FORMAT_EXTENSIBLE subformat
        }
        else if(std::memcmp(d.data() + pos, "data", 4) == 0)
        {
            if(channels == 0 || bits == 0)
                return false;
            const size_t avail  = d.size() - (pos + 8);
            const size_t bytes  = size < avail ? size : avail;
            const size_t bps    = bits / 8;
            const size_t frames = bytes / (bps * channels);
            buf.Resize(frames);
            for(size_t i = 0; i < frames; i++)
            {
                for(uint32_t c = 0; c < channels && c < 2; c++)
                {
                    const uint8_t* p = body + (i * channels + c) * bps;
                    float          x = 0.f;
                    if(fmt == 3 && bits == 32)
                        std::memcpy(&x, p, 4);
                    else if(fmt == 1 && bits == 16)
                        x = static_cast<float>(static_cast<int16_t>(Get16(p))) / 32768.f;
                    else if(fmt == 1 && bits == 24)
                    {
                        int32_t s = static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16));
                        if(s & 0x800000)
                            s -= 0x1000000;
                        x = static_cast<float>(s) / 8388608.f;
                    }
                    else
                        return false;
                    (c == 0 ? buf.l : buf.r)[i] = x;
                }
                if(channels == 1)
                    buf.r[i] = buf.l[i];
            }
            return true;
        }
        pos += 8 + size + (size & 1u);
    }
    return false;
}
} // namespace harness
