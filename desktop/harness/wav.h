// Minimal WAV writer/reader (PCM 24-bit or float32, interleaved).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace harness
{
struct StereoBuffer
{
    std::vector<float> l;
    std::vector<float> r;
    size_t             Frames() const { return l.size(); }
    void               Resize(size_t n)
    {
        l.assign(n, 0.f);
        r.assign(n, 0.f);
    }
};

// Writes 24-bit PCM (clipped to +-1). Returns false on I/O error.
bool WriteWav24(const std::string& path, const StereoBuffer& buf, int sample_rate);

// Writes the left channel as 16-bit mono PCM (small files for the web page).
bool WriteWav16Mono(const std::string& path, const std::vector<float>& x, int sample_rate);

// Reads 16/24-bit PCM or float32 WAV (mono is duplicated to both channels).
bool ReadWav(const std::string& path, StereoBuffer& buf, int& sample_rate);
} // namespace harness
