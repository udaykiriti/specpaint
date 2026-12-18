#pragma once
#include <memory>
#include <string>
#include <vector>

// shortcut: stereo is mixed down to mono, add per-channel spectrograms when stereo editing is needed.
bool loadMono(const std::string& path, std::vector<float>& out, unsigned& sampleRate, std::string& error);
bool saveWav(const std::string& path, const std::vector<float>& pcm, unsigned sampleRate);

class Player {
public:
    Player();
    ~Player();
    bool play(std::vector<float> pcm, unsigned sampleRate, size_t startSample);
    void stop();
    bool playing() const;
    size_t position() const;  // in samples

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
