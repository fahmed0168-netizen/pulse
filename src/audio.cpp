// audio.cpp - WAV + MP3 decoding to mono float
#include "audio.h"
#include <sys/stat.h>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"

bool file_exists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

std::string lower_ext(const std::string& path) {
    size_t d = path.find_last_of('.');
    if (d == std::string::npos) return "";
    std::string e = path.substr(d + 1);
    for (auto& c : e) c = (char)tolower((unsigned char)c);
    return e;
}

static bool read_file(const std::string& path, std::vector<u8>& buf, std::string& err) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        err = "cannot open file";
        return false;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) {
        fclose(f);
        err = "file is empty";
        return false;
    }
    buf.resize((size_t)n);
    size_t got = fread(buf.data(), 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) {
        err = "short read";
        return false;
    }
    return true;
}

static inline u32 rd32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static inline u16 rd16(const u8* p) { return (u16)((u16)p[0] | ((u16)p[1] << 8)); }

static bool decode_wav(const std::vector<u8>& b, AudioData& out, std::string& err) {
    if (b.size() < 44 || memcmp(b.data(), "RIFF", 4) != 0 || memcmp(b.data() + 8, "WAVE", 4) != 0) {
        err = "not a WAV file";
        return false;
    }
    size_t pos = 12;
    int fmt = 0, ch = 0, bits = 0, sr = 0;
    const u8* data = nullptr;
    size_t dataLen = 0;
    while (pos + 8 <= b.size()) {
        const u8* id = b.data() + pos;
        u32 len = rd32(b.data() + pos + 4);
        size_t body = pos + 8;
        if (body + len > b.size()) len = (u32)(b.size() - body);
        if (memcmp(id, "fmt ", 4) == 0 && len >= 16) {
            fmt = rd16(b.data() + body);
            ch = rd16(b.data() + body + 2);
            sr = (int)rd32(b.data() + body + 4);
            bits = rd16(b.data() + body + 14);
            if (fmt == 0xFFFE && len >= 26) fmt = rd16(b.data() + body + 24);
        } else if (memcmp(id, "data", 4) == 0) {
            data = b.data() + body;
            dataLen = len;
        }
        pos = body + len + (len & 1);
    }
    if (!data || ch <= 0 || sr <= 0) {
        err = "WAV missing fmt or data chunk";
        return false;
    }
    out.sr = sr;
    out.ch = ch;
    size_t frames = 0;
    if (bits == 16) frames = dataLen / (2 * ch);
    else if (bits == 8) frames = dataLen / ch;
    else if (bits == 24) frames = dataLen / (3 * ch);
    else if (bits == 32) frames = dataLen / (4 * ch);
    else {
        err = "unsupported WAV bit depth";
        return false;
    }
    out.mono.resize(frames);
    for (size_t i = 0; i < frames; i++) {
        float acc = 0;
        for (int c = 0; c < ch; c++) {
            float v = 0;
            size_t idx = i * ch + c;
            if (bits == 16) {
                v = (float)((int16_t)rd16(data + idx * 2)) / 32768.0f;
            } else if (bits == 8) {
                v = ((int)data[idx] - 128) / 128.0f;
            } else if (bits == 24) {
                const u8* p = data + idx * 3;
                int32_t s = (int32_t)((u32)p[0] << 8 | (u32)p[1] << 16 | (u32)p[2] << 24) >> 8;
                v = (float)s / 8388608.0f;
            } else if (bits == 32) {
                if (fmt == 3) {
                    float fv;
                    u32 raw = rd32(data + idx * 4);
                    memcpy(&fv, &raw, 4);
                    v = fv;
                } else {
                    v = (float)((int32_t)rd32(data + idx * 4)) / 2147483648.0f;
                }
            }
            acc += v;
        }
        out.mono[i] = acc / ch;
    }
    out.duration = (double)frames / sr;
    return true;
}

static bool decode_mp3(const std::vector<u8>& b, AudioData& out, std::string& err) {
    mp3dec_t dec;
    mp3dec_init(&dec);
    mp3dec_frame_info_t info;
    std::vector<short> pcm(MINIMP3_MAX_SAMPLES_PER_FRAME);
    std::vector<float> mono;
    size_t pos = 0;
    int sr = 0, ch = 0;
    // skip an ID3v2 tag if present
    if (b.size() > 10 && memcmp(b.data(), "ID3", 3) == 0) {
        size_t sz = ((size_t)(b[6] & 0x7f) << 21) | ((size_t)(b[7] & 0x7f) << 14) |
                    ((size_t)(b[8] & 0x7f) << 7) | (size_t)(b[9] & 0x7f);
        pos = 10 + sz;
    }
    mono.reserve(b.size() / 8);
    while (pos < b.size()) {
        int samples = mp3dec_decode_frame(&dec, b.data() + pos, (int)(b.size() - pos), pcm.data(), &info);
        if (info.frame_bytes <= 0) break;
        if (samples > 0) {
            sr = info.hz;
            ch = info.channels;
            for (int i = 0; i < samples; i++) {
                float acc = 0;
                for (int c = 0; c < info.channels; c++) acc += pcm[i * info.channels + c] / 32768.0f;
                mono.push_back(acc / info.channels);
            }
        }
        pos += (size_t)info.frame_bytes;
    }
    if (mono.empty() || sr <= 0) {
        err = "MP3 decode produced no audio";
        return false;
    }
    out.sr = sr;
    out.ch = ch;
    out.mono.swap(mono);
    out.duration = (double)out.mono.size() / sr;
    return true;
}

bool load_audio_file(const std::string& path, AudioData& out, std::string& err) {
    std::vector<u8> buf;
    if (!read_file(path, buf, err)) return false;
    std::string ext = lower_ext(path);
    if (buf.size() > 12 && memcmp(buf.data(), "RIFF", 4) == 0) return decode_wav(buf, out, err);
    if (ext == "wav") return decode_wav(buf, out, err);
    if (ext == "mp3" || (buf.size() > 2 && buf[0] == 0xFF && (buf[1] & 0xE0) == 0xE0)) return decode_mp3(buf, out, err);
    err = "unsupported audio format (use WAV or MP3)";
    return false;
}

std::vector<float> resample_linear(const std::vector<float>& in, int in_sr, int out_sr) {
    if (in_sr == out_sr) return in;
    if (in.empty() || in_sr <= 0 || out_sr <= 0) return {};
    double ratio = (double)in_sr / out_sr;
    size_t n = (size_t)(in.size() / ratio);
    std::vector<float> out(n);
    // simple box pre-filter when downsampling, then linear interpolation
    int box = (int)(ratio + 0.5);
    if (box < 1) box = 1;
    for (size_t i = 0; i < n; i++) {
        double src = i * ratio;
        int i0 = (int)src;
        double frac = src - i0;
        float a = 0, b2 = 0;
        for (int k = 0; k < box; k++) {
            int ia = i0 - box / 2 + k;
            if (ia >= 0 && (size_t)ia < in.size()) a += in[ia];
        }
        a /= box;
        int i1 = i0 + 1;
        for (int k = 0; k < box; k++) {
            int ib = i1 - box / 2 + k;
            if (ib >= 0 && (size_t)ib < in.size()) b2 += in[ib];
        }
        b2 /= box;
        out[i] = (float)(a + (b2 - a) * frac);
    }
    return out;
}
