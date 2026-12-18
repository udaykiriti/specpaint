#pragma once
#include <memory>
#include <string>
#include <vector>

using Channels = std::vector<std::vector<float>>;  // one buffer per channel, equal lengths

bool loadAudio(const std::string& path, Channels& out, unsigned& sampleRate, std::string& error);
bool saveWav(const std::string& path, const Channels& pcm, unsigned sampleRate);

class Player {
public:
    Player();
    ~Player();
    bool play(Channels pcm, unsigned sampleRate, size_t startSample);
    void stop();
    bool playing() const;
    size_t position() const;  // in samples per channel

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
