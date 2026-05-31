#include "midi_manager.h"
#include <Arduino.h>
#include <NimBLEDevice.h>

// BLE MIDI UUIDs
#define MIDI_SERVICE_UUID   "03B80E5A-EDE8-4B33-A751-6CE34EC4C700"
#define MIDI_CHAR_UUID      "7772E5DB-3868-4112-A1A9-F2669D106BF3"

static MidiManager* s_midi = nullptr;

class MidiServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
        Serial.printf("[BLE] connected, handle=%d\n", connInfo.getConnHandle());
        if (s_midi) s_midi->onConnected();
    }
    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
        Serial.printf("[BLE] disconnected, reason=%d\n", reason);
        if (s_midi) s_midi->onDisconnected();
        NimBLEDevice::startAdvertising();
    }
};

static NimBLECharacteristic* pMidiChar = nullptr;
static bool bleInitialized = false;

void MidiManager::begin(const char* deviceName) {
    s_midi = this;

    Serial.printf("[BLE] init(%s)... ", deviceName);
    NimBLEDevice::init(deviceName);
    Serial.println("ok");

    NimBLEServer* pServer = NimBLEDevice::createServer();
    if (!pServer) { Serial.println("[BLE] createServer FAILED"); return; }
    pServer->setCallbacks(new MidiServerCallbacks());

    NimBLEService* pService = pServer->createService(NimBLEUUID(MIDI_SERVICE_UUID));
    if (!pService) { Serial.println("[BLE] createService FAILED"); return; }

    pMidiChar = pService->createCharacteristic(
        NimBLEUUID(MIDI_CHAR_UUID),
        NIMBLE_PROPERTY::READ    |
        NIMBLE_PROPERTY::WRITE   |
        NIMBLE_PROPERTY::WRITE_NR |
        NIMBLE_PROPERTY::NOTIFY  |
        NIMBLE_PROPERTY::INDICATE
    );
    // CCCD descriptor (required for notify/indicate)
    pMidiChar->createDescriptor("2902",
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);

    // 配置广播
    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->addServiceUUID(NimBLEUUID(MIDI_SERVICE_UUID));
    pAdv->setName(deviceName);
    pAdv->enableScanResponse(true);
    pAdv->setPreferredParams(0x06, 0x12);

    NimBLEDevice::startAdvertising();
    Serial.printf("[BLE] advertising started, addr=%s\n",
        NimBLEDevice::getAddress().toString().c_str());

    bleInitialized = true;
}

void MidiManager::onConnected() {
    connected = true;
}

void MidiManager::onDisconnected() {
    connected = false;
    for (int i = 0; i < activeCount; i++) {
        activeNotes[i].sent_off = true;
    }
    activeCount = 0;
}

bool MidiManager::isConnected() const {
    return connected && bleInitialized;
}

void MidiManager::setEnabled(bool en) {
    enabled = en;
    if (!en && connected) {
        for (int i = 0; i < activeCount; i++) {
            noteOff(activeNotes[i].note);
        }
        activeCount = 0;
    }
}

void MidiManager::setChannel(uint8_t ch) {
    if (ch < 16) channel = ch;
}

void MidiManager::sendMidiPacket(const uint8_t* data, size_t len) {
    if (!connected || !pMidiChar) return;
    uint8_t packet[32];
    size_t pktLen = 0;
    packet[pktLen++] = 0x80;
    packet[pktLen++] = 0x80;
    for (size_t i = 0; i < len; i++) {
        packet[pktLen++] = data[i];
    }
    if (pktLen > 2) {
        pMidiChar->setValue(packet, pktLen);
        pMidiChar->notify();
    }
}

void MidiManager::noteOn(uint8_t note, uint8_t velocity) {
    if (!enabled || !connected) return;
    if (note > 127) return;
    if (velocity > 127) velocity = 127;
    if (velocity == 0) { noteOff(note); return; }

    uint8_t midi[3] = {
        (uint8_t)(0x90 | (channel & 0x0F)),
        note,
        velocity
    };
    sendMidiPacket(midi, 3);
    addActiveNote(note);
}

void MidiManager::noteOff(uint8_t note) {
    if (!connected) return;
    uint8_t midi[3] = {
        (uint8_t)(0x80 | (channel & 0x0F)),
        note,
        0
    };
    sendMidiPacket(midi, 3);

    for (int i = 0; i < activeCount; i++) {
        if (activeNotes[i].note == note) {
            activeNotes[i].sent_off = true;
        }
    }
}

void MidiManager::controlChange(uint8_t cc, uint8_t value) {
    if (!connected) return;
    uint8_t midi[3] = {
        (uint8_t)(0xB0 | (channel & 0x0F)),
        cc,
        value
    };
    sendMidiPacket(midi, 3);
}

void MidiManager::pitchBend(int16_t value) {
    if (!connected) return;
    uint8_t lsb = (uint8_t)(value & 0x7F);
    uint8_t msb = (uint8_t)((value >> 7) & 0x7F);
    uint8_t midi[3] = {
        (uint8_t)(0xE0 | (channel & 0x0F)),
        lsb,
        msb
    };
    sendMidiPacket(midi, 3);
}

void MidiManager::programChange(uint8_t prog) {
    if (!connected) return;
    uint8_t midi[2] = {
        (uint8_t)(0xC0 | (channel & 0x0F)),
        prog
    };
    sendMidiPacket(midi, 2);
}

void MidiManager::addActiveNote(uint8_t note) {
    if (activeCount >= MAX_ACTIVE) {
        for (int i = 1; i < MAX_ACTIVE; i++) {
            activeNotes[i - 1] = activeNotes[i];
        }
        activeCount = MAX_ACTIVE - 1;
    }
    activeNotes[activeCount].note = note;
    activeNotes[activeCount].start_ms = millis();
    activeNotes[activeCount].sent_off = false;
    activeCount++;
}

void MidiManager::update() {
    autoNoteOff();
}

void MidiManager::autoNoteOff() {
    uint32_t now = millis();
    for (int i = 0; i < activeCount; i++) {
        if (!activeNotes[i].sent_off && (now - activeNotes[i].start_ms > 40)) {
            noteOff(activeNotes[i].note);
            activeNotes[i].sent_off = true;
        }
    }

    int write = 0;
    for (int read = 0; read < activeCount; read++) {
        if (!activeNotes[read].sent_off) {
            if (write != read) activeNotes[write] = activeNotes[read];
            write++;
        }
    }
    activeCount = write;
}
