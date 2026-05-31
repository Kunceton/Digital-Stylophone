#pragma once

#include <cstdint>

class AudioFeedback {
public:
    void begin();
    void setEnabled(bool en);
    void setVolume(uint8_t vol);
    void setTone(float frequency, uint8_t volume);
    void silence();

private:
    bool enabled = true;
    uint8_t volume = 180;
    float current_freq = 0;
    bool playing = false;

    static const int WAVE_LEN = 64;
    uint8_t sawtooth_wav[WAVE_LEN];

    void generateSawtoothWav();
};
