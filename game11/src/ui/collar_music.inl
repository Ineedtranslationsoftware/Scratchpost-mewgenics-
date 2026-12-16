#pragma pack(push, 1)
struct FapoRegistration {
    unsigned char clsid[16];
    short friendly_name[256];
    short copyright[256];
    std::uint32_t major, minor, flags;
    std::uint32_t min_in, max_in, min_out, max_out;
};
struct FapoLockParams {
    const void* format;
    std::uint32_t max_frames;
};
struct FapoBuffer {
    void* buffer;
    std::int32_t flags;
    std::uint32_t frames;
};
struct FaudioEffectDescriptor {
    void* effect;
    std::int32_t initial_state;
    std::uint32_t output_channels;
};
struct FaudioEffectChain {
    std::uint32_t count;
    FaudioEffectDescriptor* effects;
};
struct FaudioWaveFormat {
    unsigned short tag, channels;
    std::uint32_t rate, bytes_per_second;
    unsigned short block_align, bits, extra;
};
#pragma pack(pop)

using FapoProcessFn = void(__cdecl*)(void*, std::uint32_t, const FapoBuffer*, std::uint32_t, FapoBuffer*,
                                     std::int32_t);
using FapoLockFn = std::uint32_t(__cdecl*)(void*, std::uint32_t, const FapoLockParams*, std::uint32_t,
                                           const FapoLockParams*);
using FapoAddRefFn = std::int32_t(__cdecl*)(void*);
using CreateFapoBaseFn = void(__cdecl*)(void*, const FapoRegistration*, unsigned char*, std::uint32_t,
                                        unsigned char);
using SetEffectChainFn = std::uint32_t(__cdecl*)(void*, const FaudioEffectChain*);

constexpr std::uint32_t kAudioManagerRva = 0x13C1940;
constexpr int kFapoAddRef = 0, kFapoLockForProcess = 7, kFapoProcess = 9;

alignas(16) unsigned char g_evil_fapo[1024] = {};
FapoRegistration g_evil_registration = {};
FapoLockFn g_fapo_base_lock = nullptr;
volatile LONG g_evil_attached = 0;
volatile LONG g_evil_on = 0;
volatile LONG g_evil_mute = 0;
volatile LONG g_scene_music_mute = 0;
volatile LONG g_logged_evil_lock = 0;

constexpr int kEvilLine = 16384;
float g_evil_line[2][kEvilLine];
unsigned g_evil_write = 0;
float g_evil_rate = 48000.0f;
int g_evil_channels = 2;
float g_evil_phase_a = 0.0f, g_evil_phase_b = 0.0f, g_evil_lfo = 0.0f;
float g_evil_low[2] = {}, g_evil_wet = 0.0f, g_evil_gain = 1.0f;

float EvilRead(int ch, float delay) {
    float pos = static_cast<float>(g_evil_write) - delay;
    while (pos < 0.0f) pos += kEvilLine;
    const int i = static_cast<int>(pos);
    const float f = pos - i;
    const float a = g_evil_line[ch][i & (kEvilLine - 1)];
    const float b = g_evil_line[ch][(i + 1) & (kEvilLine - 1)];
    return a + (b - a) * f;
}

float EvilShift(int ch, float phase, float window) {
    const float second = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
    const float s = std::sin(3.14159265f * phase);
    const float g = s * s;
    return EvilRead(ch, 2.0f + phase * window) * g + EvilRead(ch, 2.0f + second * window) * (1.0f - g);
}

void __cdecl EvilProcess(void* fapo, std::uint32_t in_count, const FapoBuffer* in, std::uint32_t out_count,
                         FapoBuffer* out, std::int32_t enabled) {
    if (!in_count || !out_count || !in || !out) {
        return;
    }
    const std::uint32_t frames = in[0].frames;
    float* src = static_cast<float*>(in[0].buffer);
    float* dst = static_cast<float*>(out[0].buffer);
    const int channels = g_evil_channels;
    if (dst != src) {
        MemoryCopyBytes(dst, src, sizeof(float) * frames * channels);
    }
    out[0].frames = frames;
    out[0].flags = in[0].flags;
    const bool silent_in = in[0].flags == 0;
    const float wet_target = g_evil_on && enabled ? 1.0f : 0.0f;
    const float gain_target = g_evil_mute || g_scene_music_mute ? 0.0f : 1.0f;
    const float ramp = 1.0f / (0.015f * g_evil_rate);
    const float window_a = 0.045f * g_evil_rate, window_b = 0.065f * g_evil_rate;
    const float low = 1.0f - std::exp(-6.2831853f * 2200.0f / g_evil_rate);
    const float drive = 2.4f, drive_norm = 1.0f / std::tanh(drive);
    bool touched = false;
    for (std::uint32_t i = 0; i < frames; ++i) {
        float* frame = dst + i * channels;
        for (int ch = 0; ch < 2 && ch < channels; ++ch) {
            g_evil_line[ch][g_evil_write] = silent_in ? 0.0f : frame[ch];
        }
        if (g_evil_wet < wet_target) g_evil_wet = g_evil_wet + ramp > wet_target ? wet_target : g_evil_wet + ramp;
        if (g_evil_wet > wet_target) g_evil_wet = g_evil_wet - ramp < wet_target ? wet_target : g_evil_wet - ramp;
        if (g_evil_gain < gain_target) g_evil_gain = g_evil_gain + ramp > gain_target ? gain_target : g_evil_gain + ramp;
        if (g_evil_gain > gain_target) g_evil_gain = g_evil_gain - ramp < gain_target ? gain_target : g_evil_gain - ramp;
        if (g_evil_wet > 0.0f || g_evil_gain < 1.0f) {
            touched = true;
            const float wobble = 1.0f + 0.014f * std::sin(g_evil_lfo);
            g_evil_phase_a += (1.0f - 0.707f * wobble) / window_a;
            if (g_evil_phase_a >= 1.0f) g_evil_phase_a -= 1.0f;
            g_evil_phase_b += (1.0f - 0.5f * wobble) / window_b;
            if (g_evil_phase_b >= 1.0f) g_evil_phase_b -= 1.0f;
            for (int ch = 0; ch < 2 && ch < channels; ++ch) {
                float wet = 0.8f * EvilShift(ch, g_evil_phase_a, window_a) +
                            0.55f * EvilShift(ch, g_evil_phase_b, window_b);
                wet = std::tanh(drive * wet) * drive_norm;
                g_evil_low[ch] += low * (wet - g_evil_low[ch]);
                const float dry = frame[ch];
                frame[ch] = (dry + (0.55f * g_evil_low[ch] - dry) * g_evil_wet) * g_evil_gain;
            }
            g_evil_lfo += 6.2831853f * 0.33f / g_evil_rate;
            if (g_evil_lfo > 6.2831853f) g_evil_lfo -= 6.2831853f;
        }
        g_evil_write = (g_evil_write + 1) & (kEvilLine - 1);
    }
    if (touched && silent_in) {
        out[0].flags = 1;
    }
}

std::uint32_t __cdecl EvilLock(void* fapo, std::uint32_t in_count, const FapoLockParams* in,
                               std::uint32_t out_count, const FapoLockParams* out) {
    const std::uint32_t result = g_fapo_base_lock ? g_fapo_base_lock(fapo, in_count, in, out_count, out) : 1;
    if (in_count && in && in[0].format) {
        const FaudioWaveFormat* f = static_cast<const FaudioWaveFormat*>(in[0].format);
        g_evil_channels = f->channels ? f->channels : 2;
        g_evil_rate = f->rate ? static_cast<float>(f->rate) : 48000.0f;
        char text[120];
        wsprintfA(text, "collar music: evil effect on the music (%d channels, %d Hz, lock %u)", g_evil_channels,
                  static_cast<int>(g_evil_rate), result);
        LogOnce(&g_logged_evil_lock, kOwner, text);
    }
    return result;
}

void AttachCollarMusic() {
    if (InterlockedCompareExchange(&g_evil_attached, 2, 0) != 0) {
        return;
    }
    HMODULE exe = GetModuleHandleA(nullptr);
    auto create = reinterpret_cast<CreateFapoBaseFn>(GetProcAddress(exe, "CreateFAPOBase"));
    g_fapo_base_lock = reinterpret_cast<FapoLockFn>(GetProcAddress(exe, "FAPOBase_LockForProcess"));
    auto set_chain = reinterpret_cast<SetEffectChainFn>(GetProcAddress(exe, "FAudioVoice_SetEffectChain"));
    if (!create || !g_fapo_base_lock || !set_chain || !g_game_base) {
        Log(kOwner, "collar music: FAudio functions not exported by this exe; music stays as it is");
        return;
    }
    void* const* manager_slot = reinterpret_cast<void* const*>(g_game_base + kAudioManagerRva);
    void* const* manager = IsReadableAddress(manager_slot, 8) ? static_cast<void* const*>(*manager_slot) : nullptr;
    void* const* bus = manager && IsReadableAddress(manager, 4 * 8) ? static_cast<void* const*>(manager[3]) : nullptr;
    void* voice = bus && IsReadableAddress(bus, 8) ? bus[0] : nullptr;
    if (!voice) {
        Log(kOwner, "collar music: music bus not found; music stays as it is");
        return;
    }
    FapoRegistration& r = g_evil_registration;
    const unsigned char kClsid[16] = {0x52, 0x45, 0x41, 0x54, 0x65, 0x76, 0x69, 0x6C,
                                      0x6D, 0x75, 0x73, 0x69, 0x63, 0x00, 0x01, 0x02};
    MemoryCopyBytes(r.clsid, kClsid, 16);
    const char kName[] = "ReAbandoned evil music";
    for (int i = 0; kName[i]; ++i) r.friendly_name[i] = kName[i];
    r.major = 1;
    r.flags = 0x1F;
    r.min_in = r.max_in = r.min_out = r.max_out = 1;
    create(g_evil_fapo, &r, nullptr, 0, 0);
    void** fns = reinterpret_cast<void**>(g_evil_fapo);
    fns[kFapoLockForProcess] = reinterpret_cast<void*>(&EvilLock);
    fns[kFapoProcess] = reinterpret_cast<void*>(&EvilProcess);
    reinterpret_cast<FapoAddRefFn>(fns[kFapoAddRef])(g_evil_fapo);
    FaudioEffectDescriptor effect = {g_evil_fapo, 1, 2};
    FaudioEffectChain chain = {1, &effect};
    const std::uint32_t result = set_chain(voice, &chain);
    char text[96];
    wsprintfA(text, "collar music: effect chain on the music bus: %s (%u)", result ? "failed" : "ok", result);
    Log(kOwner, text);
    if (result == 0) {
        InterlockedExchange(&g_evil_attached, 1);
    }
}

void SetCollarMusic(bool evil, bool mute) {
    InterlockedExchange(&g_evil_on, evil ? 1 : 0);
    InterlockedExchange(&g_evil_mute, mute ? 1 : 0);
}
