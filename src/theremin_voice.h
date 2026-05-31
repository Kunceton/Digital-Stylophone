#pragma once

#include "theremin_engine.h"
#include <cstdint>

class MidiManager;
class AudioFeedback;

enum OctaveLevel {
    OCTAVE_LOW = 0,
    OCTAVE_MID = 1,
    OCTAVE_HIGH = 2,
    OCTAVE_COUNT = 3
};

// 底部行：12 个自然音 (白键)，C 从第 3 个位置开始
static const int BOTTOM_KEYS = 12;
static const uint8_t BOTTOM_SEMI[] = {9, 11, 12, 14, 16, 17, 19, 21, 23, 24, 26, 28};
static const char* BOTTOM_LABELS[] = {"A","B","C","D","E","F","G","A","B","C","D","E"};

// 顶部行：8 个黑键 (升降号)
static const int TOP_KEYS = 8;
static const int TOP_LEFT[] = {0, 2, 3, 5, 6, 7, 9, 10};
static const int TOP_OFFSET[] = {1, 1, 1, 1, 1, 1, 1, 1};
static const char* TOP_LABELS[] = {"A#","C#","D#","F#","G#","A#","C#","D#"};

class ThereminVoice {
public:
    void begin();

    void onAngleChange(const ThereminState& state, bool playHeld, MidiManager& midi, AudioFeedback& audio);

    void nextOctave();
    OctaveLevel octave() const;
    const char* octaveStr() const;
    const char* noteName() const;        // 最近的音符名（返回实例 buffer，调用方需立即使用或拷贝）
    uint8_t currentNote() const;         // 最近的 MIDI 音符
    float currentFrequency() const;      // 平滑后的实际频率
    bool isPlaying() const;
    int currentKeyIndex() const;
    int currentRow() const;
    void setVolume(uint8_t vol) { settingsVolume = vol; }

private:
    OctaveLevel oct = OCTAVE_MID;
    uint8_t current_note = 60;
    int current_key = -1;
    int current_row = 0;
    bool note_playing = false;

    // 滑音相关
    float smoothed_freq = 0.0f;
    float base_freq = 0.0f;
    uint8_t settingsVolume = 230;
    static constexpr float PORTAMENTO_ALPHA = 0.35f;
    static constexpr float FREQ_CHANGE_THRESHOLD = 2.0f;
    static constexpr float NOTE_CHANGE_CENTS = 50.0f;

    mutable char name_buf[8] = "";  // 实例级 note name buffer，避免 static 竞态

    int angleToBottomKey(float roll_angle);
    float angleToContinuousFreq(float roll_angle);
    int findNearestTopKey(int bottomKey);
    uint8_t rowKeyToNote(int key, int row, OctaveLevel oct);
    static float noteToFrequency(uint8_t note);
    static float centsToRatio(float cents);
};
