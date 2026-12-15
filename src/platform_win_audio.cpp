// platform_win_audio.cpp - waveOut streaming playback of the decoded song
#include "platform.h"

#include <windows.h>
#include <mmsystem.h>

#include <string>
#include <vector>

static const int NBUF = 4;
static const int BUF_FRAMES = 2048;

struct OutBuf {
    WAVEHDR hdr;
    std::vector<short> data;
    bool queued = false;
};

static HWAVEOUT g_wo = nullptr;
static OutBuf g_bufs[NBUF];
static std::vector<short> g_pcm;
static AudioData g_decoded;
static size_t g_frames = 0;
static size_t g_write_frame = 0;
static size_t g_base_frames = 0;
static int g_sr = 44100;
static int g_volume = 80;
static volatile bool g_running = false;
static volatile bool g_paused = false;
static HANDLE g_thread = nullptr;
static bool g_lock_ready = false;
static CRITICAL_SECTION g_lock;

namespace plat {
static void stop_thread();
}

static DWORD WINAPI audio_thread(LPVOID) {
    while (g_running) {
        if (!g_paused) {
            EnterCriticalSection(&g_lock);
            for (int i = 0; i < NBUF && g_running; i++) {
                OutBuf& b = g_bufs[i];
                if (b.queued && !(b.hdr.dwFlags & WHDR_DONE)) continue;
                size_t remaining = g_frames > g_write_frame ? g_frames - g_write_frame : 0;
                size_t n = remaining < (size_t)BUF_FRAMES ? remaining : (size_t)BUF_FRAMES;
                if (n > 0) memcpy(b.data.data(), g_pcm.data() + g_write_frame * 2, n * 2 * sizeof(short));
                if (n < (size_t)BUF_FRAMES) memset(b.data.data() + n * 2, 0, (BUF_FRAMES - n) * 2 * sizeof(short));
                g_write_frame += n;
                b.hdr.dwBufferLength = BUF_FRAMES * 2 * sizeof(short);
                b.hdr.dwFlags &= ~WHDR_DONE;
                if (waveOutWrite(g_wo, &b.hdr, sizeof(WAVEHDR)) == MMSYSERR_NOERROR) b.queued = true;
                else b.queued = false;
            }
            LeaveCriticalSection(&g_lock);
        }
        Sleep(2);
    }
    return 0;
}

namespace plat {

static void stop_thread() {
    g_running = false;
    if (g_thread) {
        WaitForSingleObject(g_thread, 1000);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_wo) waveOutReset(g_wo);
}

bool audio_open(const std::string& path, std::string& err) {
    audio_stop();
    AudioData ad;
    if (!load_audio_file(path, ad, err)) return false;
    if (ad.mono.empty()) {
        err = "no audio in file";
        return false;
    }
    g_sr = ad.sr > 0 ? ad.sr : 44100;
    g_frames = ad.mono.size();
    g_pcm.resize(g_frames * 2);
    for (size_t i = 0; i < g_frames; i++) {
        float v = ad.mono[i];
        if (v > 1.f) v = 1.f;
        if (v < -1.f) v = -1.f;
        short s = (short)(v * 32000.0f);
        g_pcm[i * 2] = s;
        g_pcm[i * 2 + 1] = s;
    }
    g_decoded = ad;

    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = (DWORD)g_sr;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = (DWORD)(g_sr * 4);
    if (waveOutOpen(&g_wo, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        err = "no audio output device";
        g_wo = nullptr;
        return false;
    }
    if (!g_lock_ready) {
        InitializeCriticalSection(&g_lock);
        g_lock_ready = true;
    }
    for (int i = 0; i < NBUF; i++) {
        OutBuf& b = g_bufs[i];
        b.data.assign(BUF_FRAMES * 2, 0);
        memset(&b.hdr, 0, sizeof(WAVEHDR));
        b.hdr.lpData = (LPSTR)b.data.data();
        b.hdr.dwBufferLength = BUF_FRAMES * 2 * sizeof(short);
        waveOutPrepareHeader(g_wo, &b.hdr, sizeof(WAVEHDR));
        b.queued = false;
    }
    audio_volume(g_volume);
    return true;
}

const AudioData& audio_data() { return g_decoded; }

void audio_play(double from_sec) {
    if (!g_wo) return;
    stop_thread();
    g_write_frame = (size_t)(from_sec * g_sr);
    if (g_write_frame > g_frames) g_write_frame = g_frames;
    g_base_frames = g_write_frame;
    g_paused = false;
    g_running = true;
    for (int i = 0; i < NBUF; i++) g_bufs[i].queued = false;
    g_thread = CreateThread(nullptr, 0, audio_thread, nullptr, 0, nullptr);
    if (g_thread) SetThreadPriority(g_thread, THREAD_PRIORITY_ABOVE_NORMAL);
}

void audio_stop() {
    stop_thread();
    if (g_wo) {
        waveOutClose(g_wo);
        g_wo = nullptr;
    }
}

void audio_pause(bool p) {
    if (!g_wo) return;
    g_paused = p;
    if (p) waveOutPause(g_wo);
    else waveOutRestart(g_wo);
}

bool audio_playing() { return g_running && !g_paused; }

double audio_pos() {
    if (!g_wo) return 0;
    MMTIME mt;
    mt.wType = TIME_SAMPLES;
    if (waveOutGetPosition(g_wo, &mt, sizeof(mt)) != MMSYSERR_NOERROR) return 0;
    if (mt.wType != TIME_SAMPLES) return 0;
    return (double)g_base_frames / g_sr + (double)mt.u.sample / g_sr;
}

void audio_volume(int pct) {
    g_volume = clampi(pct, 0, 100);
    if (!g_wo) return;
    DWORD v = (DWORD)(g_volume * 65535 / 100);
    waveOutSetVolume(g_wo, v | (v << 16));
}

}  // namespace plat
