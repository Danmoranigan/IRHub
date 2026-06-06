#pragma once

#include <Arduino.h>
#include <vector>

// =====================================================
// IR Output Selection
// =====================================================

enum EmitterTarget
{
    EMITTER_TX1,
    EMITTER_TX2,
    EMITTER_BOTH
};

// =====================================================
// Learned IR Code
// =====================================================

struct LearnResult
{
    bool available = false;

    bool decoded = false;

    String protocol;

    uint64_t value = 0;

    uint16_t bits = 0;

    uint16_t rawLen = 0;

    std::vector<uint16_t> rawData;
};

// =====================================================
// Engine
// =====================================================

bool irBegin();

void irLoop();

// =====================================================
// Learning
// =====================================================

void startLearning();

bool learningActive();

bool hasLearnedCode();

LearnResult getLearnedCode();

bool fetchLearnedCode(
    std::vector<uint16_t>& rawData);

// =====================================================
// Transmit
// =====================================================

bool sendRawCode(
    const std::vector<uint16_t>& rawData,
    EmitterTarget target);

bool sendDecodedCode(
    const String& protocol,
    uint64_t value,
    uint16_t bits,
    EmitterTarget target);

// =====================================================
// Pass Through
// =====================================================

void setPassThrough(bool enabled);

bool getPassThrough();

// =====================================================
// Status
// =====================================================

String getLastIRInfo();