#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "audio.h"

#include <algorithm>
#include <atomic>
#include <cstring>

bool loadAudio(const std::string& path, Channels& out, unsigned& sampleRate, std::string& error) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 0, 0);  // native channels and rate
    ma_decoder dec;
    if (ma_decoder_init_file(path.c_str(), &cfg, &dec) != MA_SUCCESS) {
        error = "unsupported or unreadable audio file";
        return false;
    }
    ma_format fmt;
    ma_uint32 ch, sr;
    ma_decoder_get_data_format(&dec, &fmt, &ch, &sr, nullptr, 0);
    if (ch == 0) {
        ma_decoder_uninit(&dec);
        error = "file reports no channels";
        return false;
    }
    out.assign(ch, {});
    std::vector<float> chunk(4096 * size_t(ch));
    for (;;) {
        ma_uint64 got = 0;
        ma_result r = ma_decoder_read_pcm_frames(&dec, chunk.data(), 4096, &got);
        for (ma_uint32 c = 0; c < ch; c++)
            for (ma_uint64 i = 0; i < got; i++) out[c].push_back(chunk[i * ch + c]);
        if (r == MA_AT_END || got == 0) break;
        if (r != MA_SUCCESS) {
            ma_decoder_uninit(&dec);
            error = "decode error";
            return false;
        }
    }
    ma_decoder_uninit(&dec);
    sampleRate = sr;
    if (out[0].empty()) error = "file has no audio";
    return !out[0].empty();
}

bool saveWav(const std::string& path, const Channels& pcm, unsigned sampleRate) {
    if (pcm.empty()) return false;
    const size_t ch = pcm.size(), frames = pcm[0].size();
    std::vector<float> interleaved(ch * frames);
    for (size_t c = 0; c < ch; c++)
        for (size_t i = 0; i < frames; i++) interleaved[i * ch + c] = pcm[c][i];
    ma_encoder_config cfg = ma_encoder_config_init(ma_encoding_format_wav, ma_format_f32, ma_uint32(ch), sampleRate);
    ma_encoder enc;
    if (ma_encoder_init_file(path.c_str(), &cfg, &enc) != MA_SUCCESS) return false;
    ma_uint64 written = 0;
    ma_result r = ma_encoder_write_pcm_frames(&enc, interleaved.data(), frames, &written);
    ma_encoder_uninit(&enc);
    return r == MA_SUCCESS && written == frames;
}

struct Player::Impl {
    ma_device device{};
    bool open = false;
    Channels pcm;
    std::atomic<size_t> pos{0};
    std::atomic<bool> playing{false};

    static void callback(ma_device* dev, void* out, const void*, ma_uint32 frames) {
        auto* self = static_cast<Impl*>(dev->pUserData);
        auto* dst = static_cast<float*>(out);
        const size_t ch = self->pcm.size(), len = self->pcm[0].size();
        const size_t p = self->pos.load();
        const size_t n = p < len ? std::min<size_t>(frames, len - p) : 0;
        for (size_t i = 0; i < n; i++)
            for (size_t c = 0; c < ch; c++) dst[i * ch + c] = self->pcm[c][p + i];
        std::memset(dst + n * ch, 0, (frames - n) * ch * sizeof(float));
        self->pos = p + n;
        if (n < frames) self->playing = false;
    }
};

Player::Player() : d(std::make_unique<Impl>()) {}
Player::~Player() { stop(); }

bool Player::play(Channels pcm, unsigned sampleRate, size_t startSample) {
    stop();
    if (pcm.empty() || pcm[0].empty()) return false;
    d->pcm = std::move(pcm);
    d->pos = std::min(startSample, d->pcm[0].size());
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = ma_uint32(d->pcm.size());
    cfg.sampleRate = sampleRate;
    cfg.dataCallback = Impl::callback;
    cfg.pUserData = d.get();
    if (ma_device_init(nullptr, &cfg, &d->device) != MA_SUCCESS) return false;
    d->open = true;
    d->playing = true;
    if (ma_device_start(&d->device) != MA_SUCCESS) {
        stop();
        return false;
    }
    return true;
}

void Player::stop() {
    if (d->open) ma_device_uninit(&d->device);  // joins the audio thread before pcm can change
    d->open = false;
    d->playing = false;
}

bool Player::playing() const { return d->playing; }
size_t Player::position() const { return d->pos; }
