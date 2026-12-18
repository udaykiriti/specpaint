#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "audio.h"

#include <algorithm>
#include <atomic>
#include <cstring>

bool loadMono(const std::string& path, std::vector<float>& out, unsigned& sampleRate, std::string& error) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, 0);  // 0 = keep native rate
    ma_decoder dec;
    if (ma_decoder_init_file(path.c_str(), &cfg, &dec) != MA_SUCCESS) {
        error = "unsupported or unreadable audio file";
        return false;
    }
    ma_format fmt;
    ma_uint32 ch, sr;
    ma_decoder_get_data_format(&dec, &fmt, &ch, &sr, nullptr, 0);
    out.clear();
    float chunk[4096];
    for (;;) {
        ma_uint64 got = 0;
        ma_result r = ma_decoder_read_pcm_frames(&dec, chunk, 4096, &got);
        out.insert(out.end(), chunk, chunk + got);
        if (r == MA_AT_END || got == 0) break;
        if (r != MA_SUCCESS) {
            ma_decoder_uninit(&dec);
            error = "decode error";
            return false;
        }
    }
    ma_decoder_uninit(&dec);
    sampleRate = sr;
    if (out.empty()) error = "file has no audio";
    return !out.empty();
}

bool saveWav(const std::string& path, const std::vector<float>& pcm, unsigned sampleRate) {
    ma_encoder_config cfg = ma_encoder_config_init(ma_encoding_format_wav, ma_format_f32, 1, sampleRate);
    ma_encoder enc;
    if (ma_encoder_init_file(path.c_str(), &cfg, &enc) != MA_SUCCESS) return false;
    ma_uint64 written = 0;
    ma_result r = ma_encoder_write_pcm_frames(&enc, pcm.data(), pcm.size(), &written);
    ma_encoder_uninit(&enc);
    return r == MA_SUCCESS && written == pcm.size();
}

struct Player::Impl {
    ma_device device{};
    bool open = false;
    std::vector<float> pcm;
    std::atomic<size_t> pos{0};
    std::atomic<bool> playing{false};

    static void callback(ma_device* dev, void* out, const void*, ma_uint32 frames) {
        auto* self = static_cast<Impl*>(dev->pUserData);
        auto* dst = static_cast<float*>(out);
        const size_t p = self->pos.load();
        const size_t n = p < self->pcm.size() ? std::min<size_t>(frames, self->pcm.size() - p) : 0;
        std::memcpy(dst, self->pcm.data() + p, n * sizeof(float));
        std::memset(dst + n, 0, (frames - n) * sizeof(float));
        self->pos = p + n;
        if (n < frames) self->playing = false;
    }
};

Player::Player() : d(std::make_unique<Impl>()) {}
Player::~Player() { stop(); }

bool Player::play(std::vector<float> pcm, unsigned sampleRate, size_t startSample) {
    stop();
    d->pcm = std::move(pcm);
    d->pos = std::min(startSample, d->pcm.size());
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 1;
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
