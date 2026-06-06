#pragma once

#include <Arduino.h>
#include <vector>

// =====================================================
// Device Configuration
// =====================================================

struct DeviceConfig
{
    String name;
    String emitter;
};

// =====================================================
// IR Command
// =====================================================

struct IRCommand
{
    bool decoded = false;

    String protocol;

    uint64_t value = 0;

    uint16_t bits = 0;

    uint16_t rawLen = 0;

    std::vector<uint16_t> rawData;
};

// =====================================================
// Filesystem
// =====================================================

bool storageBegin();

// =====================================================
// Devices
// =====================================================

bool loadDevices(
    std::vector<DeviceConfig>& devices);

bool saveDevices(
    const std::vector<DeviceConfig>& devices);

bool addDevice(
    const String& name,
    const String& emitter);

bool removeDevice(
    const String& name);

bool listDevices(
    std::vector<String>& devices);

bool getDeviceEmitter(
    const String& deviceName,
    String& emitter);

bool listCommands(
    const String& deviceName,
    std::vector<String>& commands);

// =====================================================
// Commands
// =====================================================

bool saveCommand(
    const String& deviceName,
    const String& commandName,
    const IRCommand& command);

bool loadCommand(
    const String& deviceName,
    const String& commandName,
    IRCommand& command);

bool deleteCommand(
    const String& deviceName,
    const String& commandName);

// =====================================================
// Legacy Raw Support
// =====================================================

bool saveIRCode(
    const String& fileName,
    uint16_t* rawData,
    uint16_t rawLen);

bool loadIRCode(
    const String& fileName,
    std::vector<uint16_t>& rawData);