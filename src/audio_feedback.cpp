#include "audio_feedback.h"
#include <M5Unified.h>
#include <cmath>

static const int AUDIO_CH = 0;

void AudioFeedback::begin() {
    M5.Speaker.setVolume(volume);
    generateSawtoothWav();
}

void AudioFeedback::setEnabled(bool en) {
    enabled = en;
    if (!en) {
        M5.Speaker.stop();
        playing = false;
    }
}

void AudioFeedback::setVolume(uint8_t vol) {
    volume = vol;
    M5.Speaker.setVolume(vol);
}

void AudioFeedback::setTone(float frequency, uint8_t vol) {
    if (!enabled) return;

    M5.Speaker.setVolume(vol);

    bool freqChanged = fabsf(frequency - current_freq) > 1.0f;

    if (!playing) {
        // 首次按下：立即播放
        M5.Speaker.tone(frequency, UINT32_MAX, AUDIO_CH, true, sawtooth_wav, WAVE_LEN);
        current_freq = frequency;
        playing = true;
    } else if (freqChanged) {
        // 频率变化（滑音）：更新频率
        M5.Speaker.tone(frequency, UINT32_MAX, AUDIO_CH, true, sawtooth_wav, WAVE_LEN);
        current_freq = frequency;
    }
    // 频率没变：什么都不做，让扬声器持续播放
}

void AudioFeedback::silence() {
    if (playing) {
        M5.Speaker.stop();
        playing = false;
        current_freq = 0;
    }
}

void AudioFeedback::generateSawtoothWav() {
    // 生成一个周期的锯齿波（unsigned 8-bit），用于 tone() 的波表
    for (int i = 0; i < WAVE_LEN; i++) {
        sawtooth_wav[i] = (uint8_t)(i * 255 / (WAVE_LEN - 1));
    }
}
