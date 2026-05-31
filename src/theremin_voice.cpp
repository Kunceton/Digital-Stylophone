#include "theremin_voice.h"
#include "midi_manager.h"
#include "audio_feedback.h"
#include <M5Unified.h>
#include <cmath>
#include <cstdio>

static const char* NOTE_NAMES[] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

void ThereminVoice::begin() {
    note_playing = false;
    current_key = -1;
    current_row = 0;
    current_note = 60;
    smoothed_freq = 0.0f;
    base_freq = 0.0f;
}

void ThereminVoice::onAngleChange(const ThereminState& state, bool playHeld, MidiManager& midi, AudioFeedback& audio) {
    // 计算目标音符（用于 UI 和 MIDI）
    int bottomKey = angleToBottomKey(state.roll_angle);
    int newRow = (state.pitch_angle < -10.0f) ? 1 : 0;  // 外倾>10°→半音
    int newKey = (newRow == 1) ? findNearestTopKey(bottomKey) : bottomKey;
    uint8_t newNote = rowKeyToNote(newKey, newRow, oct);
    float newBaseFreq = noteToFrequency(newNote);

    // 角度变化量判断：静止时吸附到精确音高
    float absDelta = fabsf(state.roll_delta);
    bool isStable = (absDelta < 0.8f);

    float targetFreq;
    if (isStable) {
        // 静止：直接用精确音高
        targetFreq = newBaseFreq;
    } else {
        // 转动中：用连续频率做滑音
        targetFreq = angleToContinuousFreq(state.roll_angle);
    }

    // 低通滤波平滑频率过渡
    if (smoothed_freq < 1.0f) {
        smoothed_freq = targetFreq;
    } else {
        smoothed_freq = PORTAMENTO_ALPHA * targetFreq + (1.0f - PORTAMENTO_ALPHA) * smoothed_freq;
    }

    if (playHeld) {
        bool noteChanged = (newNote != current_note);

        if (!note_playing) {
            // 首次按下
            current_note = newNote;
            current_key = newKey;
            current_row = newRow;
            base_freq = newBaseFreq;
            midi.noteOn(current_note, 100);
            note_playing = true;
            if (!midi.isConnected()) audio.setTone(smoothed_freq, settingsVolume);
        } else {
            // 持续按住 — 滑音
            if (noteChanged) {
                midi.noteOff(current_note);
                current_note = newNote;
                current_key = newKey;
                current_row = newRow;
                base_freq = newBaseFreq;
                midi.noteOn(current_note, 100);
            }
            if (!midi.isConnected()) audio.setTone(smoothed_freq, settingsVolume);
        }
    } else {
        if (note_playing) {
            midi.noteOff(current_note);
            note_playing = false;
            if (!midi.isConnected()) audio.silence();
        }
        // 滞回切换：偏离键边界 > 3° 才切键，防振动跳键
        if (current_key < 0) {
            current_key = newKey;
            current_note = newNote;
            base_freq = newBaseFreq;
        } else if (newKey != current_key) {
            // 边界：-60 + (minKey+1)*10 即 -50 + minKey*10
            int minK = (newKey < current_key) ? newKey : current_key;
            float boundary = -50.0f + minK * 10.0f;
            if (state.roll_angle > boundary + 3.0f || state.roll_angle < boundary - 3.0f) {
                current_key = newKey;
                current_note = newNote;
                base_freq = newBaseFreq;
            }
        }
        if (newRow != current_row) {
            current_row = newRow;
        }
    }
}

// 非线性映射：中心扩展、边缘压缩，指数 1.5
static float curveAngle(float roll) {
    float t = (roll + 60.0f) / 120.0f;  // 归一化 0..1
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    if (t < 0.5f)
        t = 0.5f * powf(t / 0.5f, 1.5f);
    else
        t = 0.5f + 0.5f * powf((t - 0.5f) / 0.5f, 1.5f);
    return t * 120.0f - 60.0f;  // 还原角度
}

int ThereminVoice::angleToBottomKey(float roll_angle) {
    float curved = curveAngle(roll_angle);
    int key = (int)((curved + 60.0f) / 120.0f * BOTTOM_KEYS);
    if (key >= BOTTOM_KEYS) key = BOTTOM_KEYS - 1;
    if (key < 0) key = 0;
    return key;
}

float ThereminVoice::angleToContinuousFreq(float roll_angle) {
    float curved = curveAngle(roll_angle);
    float t = (curved + 60.0f) / 120.0f;

    // 计算基准八度的最低和最高频率
    uint8_t baseOctave = 2 + (uint8_t)oct;
    uint8_t lowNote = (baseOctave + 1) * 12 + BOTTOM_SEMI[0];           // 第一个音
    uint8_t highNote = (baseOctave + 1) * 12 + BOTTOM_SEMI[BOTTOM_KEYS - 1]; // 最后一个音
    float lowFreq = noteToFrequency(lowNote);
    float highFreq = noteToFrequency(highNote);

    // 对数插值（音高在对数尺度上线性变化）
    float logFreq = logf(lowFreq) + t * (logf(highFreq) - logf(lowFreq));
    return expf(logFreq);
}

int ThereminVoice::findNearestTopKey(int bottomKey) {
    int best = 0;
    int bestDist = 999;
    for (int i = 0; i < TOP_KEYS; i++) {
        int dist = abs(TOP_LEFT[i] - bottomKey);
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        }
    }
    return best;
}

uint8_t ThereminVoice::rowKeyToNote(int key, int row, OctaveLevel o) {
    uint8_t baseNote = (2 + (uint8_t)o + 1) * 12;
    uint8_t note;
    if (row == 0) {
        note = baseNote + BOTTOM_SEMI[key];
    } else {
        int leftKey = TOP_LEFT[key];
        note = baseNote + BOTTOM_SEMI[leftKey] + TOP_OFFSET[key];
    }
    if (note > 127) note = 127;
    return note;
}

float ThereminVoice::noteToFrequency(uint8_t note) {
    return 440.0f * powf(2.0f, ((float)note - 69.0f) / 12.0f);
}

float ThereminVoice::centsToRatio(float cents) {
    return powf(2.0f, cents / 1200.0f);
}

void ThereminVoice::nextOctave() {
    switch (oct) {
    case OCTAVE_LOW:  oct = OCTAVE_MID; break;
    case OCTAVE_MID:  oct = OCTAVE_HIGH; break;
    case OCTAVE_HIGH: oct = OCTAVE_LOW; break;
    default: oct = OCTAVE_MID; break;
    }
}

OctaveLevel ThereminVoice::octave() const { return oct; }

const char* ThereminVoice::octaveStr() const {
    switch (oct) {
    case OCTAVE_LOW:  return "LOW";
    case OCTAVE_MID:  return "MID";
    case OCTAVE_HIGH: return "HIGH";
    default: return "MID";
    }
}

const char* ThereminVoice::noteName() const {
    int octave = (current_note / 12) - 1;
    const char* name = NOTE_NAMES[current_note % 12];
    memset(name_buf, 0, sizeof(name_buf));
    snprintf(name_buf, sizeof(name_buf), "%s%d", name, octave);
    return name_buf;
}

uint8_t ThereminVoice::currentNote() const { return current_note; }
float ThereminVoice::currentFrequency() const { return smoothed_freq; }
bool ThereminVoice::isPlaying() const { return note_playing; }
int ThereminVoice::currentKeyIndex() const { return current_key; }
int ThereminVoice::currentRow() const { return current_row; }
