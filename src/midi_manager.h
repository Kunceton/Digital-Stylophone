#pragma once

#include <cstdint>
#include <cstddef>

// BLE MIDI 管理（使用 Arduino 内置 BLE / Bluedroid）
class MidiManager {
public:
    void begin(const char* deviceName = "Digital-Shaker");

    // 连接回调
    void onConnected();
    void onDisconnected();

    bool isConnected() const;
    bool isEnabled() const { return enabled; }
    void setEnabled(bool en);
    void setChannel(uint8_t ch);

    void noteOn(uint8_t note, uint8_t velocity);
    void noteOff(uint8_t note);
    void controlChange(uint8_t cc, uint8_t value);
    void pitchBend(int16_t value);
    void programChange(uint8_t prog);

    void update();  // auto noteOff

private:
    uint8_t channel = 0;
    bool connected = false;
    bool enabled = true;

    static const int MAX_ACTIVE = 8;
    struct ActiveNote {
        uint8_t note;
        uint32_t start_ms;
        bool sent_off = false;
    };
    ActiveNote activeNotes[MAX_ACTIVE];
    int activeCount = 0;

    void addActiveNote(uint8_t note);
    void autoNoteOff();
    void sendMidiPacket(const uint8_t* data, size_t len);
};
