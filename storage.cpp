#include "storage.h"
#include "config.h"

#include <SPIFFS.h>
#include <ArduinoJson.h>
static String makeSafePathComponent(const String& value)
{
  String safe;
  safe.reserve(value.length());

  for (size_t i = 0; i < value.length(); i++) {
    char c = value[i];

    if ((c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '-' ||
        c == '_') {
      safe += c;
    } else if (c == ' ') {
      safe += '_';
    } else {
      safe += '_';
    }
  }

  return safe;
}

static bool isValidName(
    const String& value,
    uint16_t maxLen)
{
  if (value.length() == 0 ||
      value.length() > maxLen) {
    return false;
  }

  for (size_t i = 0; i < value.length(); i++) {
    char c = value[i];

    if (c == ' ' || c == '-' || c == '_' ||
        isAlphaNumeric(c)) {
      continue;
    }

    return false;
  }

  return true;
}

bool storageBegin() {
  Serial.println();
  Serial.println("=================================");
  Serial.println("SPIFFS Initialization");
  Serial.println("=================================");

  if (!SPIFFS.begin(false)) {
    Serial.println("Formatting SPIFFS...");

    SPIFFS.format();

    if (!SPIFFS.begin(false)) {
      Serial.println("ERROR: SPIFFS mount failed");
      return false;
    }
  }

  if (!SPIFFS.exists(DEVICE_DIR))
    SPIFFS.mkdir(DEVICE_DIR);

  if (!SPIFFS.exists(CODE_DIR))
    SPIFFS.mkdir(CODE_DIR);

  Serial.println("SPIFFS ready");
  Serial.println();

  return true;
}

bool loadDevices(std::vector<DeviceConfig>& devices) {
  devices.clear();

  File root = SPIFFS.open(DEVICE_DIR);

  if (!root)
    return false;

  File file = root.openNextFile();

  while (file) {
    DynamicJsonDocument doc(256);

    if (deserializeJson(doc, file)) {
      file = root.openNextFile();
      continue;
    }

    DeviceConfig d;

    d.name = doc["name"].as<String>();
    d.emitter = doc["emitter"].as<String>();

    devices.push_back(d);

    file = root.openNextFile();
  }

  return true;
}

bool saveDevices(const std::vector<DeviceConfig>& devices) {
  bool result = true;

  for (const auto& d : devices) {
    if (!addDevice(d.name, d.emitter))
      result = false;
  }

  return result;
}

bool addDevice(
  const String& name,
  const String& emitter) {
  if (!isValidName(name, MAX_DEVICE_NAME_LEN))
    return false;

  String safeName = makeSafePathComponent(name);
  String path =
    String(DEVICE_DIR) + "/" + safeName + ".json";

  File f = SPIFFS.open(path, "w");

  if (!f)
    return false;

  DynamicJsonDocument doc(256);

  doc["name"] = name;
  doc["emitter"] = emitter;

  serializeJson(doc, f);

  f.close();

  return true;
}

bool removeDevice(const String& name)
{
  if (!isValidName(name, MAX_DEVICE_NAME_LEN))
    return false;

  String safeDevice = makeSafePathComponent(name);

  std::vector<String> commandFiles;

  File codeRoot = SPIFFS.open(CODE_DIR);
  if (codeRoot)
  {
    File file = codeRoot.openNextFile();

    while (file)
    {
      String filename = file.name();
      file.close();

      if (filename.indexOf(safeDevice + "_") >= 0 ||
          filename.indexOf(name + "_") >= 0)
      {
        commandFiles.push_back(filename);
      }

      file = codeRoot.openNextFile();
    }
  }

  for (const auto& filename : commandFiles)
  {
    SPIFFS.remove(filename);
  }

  File deviceRoot = SPIFFS.open(DEVICE_DIR);
  if (!deviceRoot)
    return false;

  File deviceFile = deviceRoot.openNextFile();

  while (deviceFile)
  {
    String filename = deviceFile.name();

    String storedName;
    DynamicJsonDocument doc(256);

    if (!deserializeJson(doc, deviceFile))
    {
      storedName = doc["name"] | "";
    }

    deviceFile.close();

    String baseName = filename;
    int slash = baseName.lastIndexOf('/');
    if (slash >= 0)
      baseName = baseName.substring(slash + 1);

    if (baseName.endsWith(".json"))
      baseName.remove(baseName.length() - 5);

    if (storedName == name ||
        baseName == name ||
        baseName == safeDevice)
    {
      String fullPath = String(DEVICE_DIR) + "/" + baseName + ".json";

      if (SPIFFS.exists(fullPath))
      {
        return SPIFFS.remove(fullPath);
      }

      return SPIFFS.remove(filename);
    }

    deviceFile = deviceRoot.openNextFile();
  }

  return false;
}

bool listDevices(
  std::vector<String>& devices) {
  devices.clear();

  File root = SPIFFS.open(DEVICE_DIR);

  if (!root)
    return false;

  File file = root.openNextFile();

  while (file) {
    String name = file.name();
    int slash = name.lastIndexOf('/');

    if (slash >= 0)
      name = name.substring(slash + 1);

    if (!name.endsWith(".json")) {
      file = root.openNextFile();
      continue;
    }

    String fallbackName =
      name.substring(0, name.length() - 5);

    DynamicJsonDocument doc(256);

    if (deserializeJson(doc, file)) {
      devices.push_back(fallbackName);
      file = root.openNextFile();
      continue;
    }
    String storedName =
      doc["name"].as<String>();

    if (storedName.length() == 0)
      storedName = fallbackName;

    devices.push_back(storedName);

    file = root.openNextFile();
  }

  return true;
}

bool getDeviceEmitter(
  const String& deviceName,
  String& emitter) {
  String path =
    String(DEVICE_DIR) + "/" + makeSafePathComponent(deviceName) + ".json";

  File f = SPIFFS.open(path, "r");

  if (!f)
    return false;

  DynamicJsonDocument doc(256);

  if (deserializeJson(doc, f)) {
    f.close();
    return false;
  }

  emitter =
    doc["emitter"] | "BOTH";

  f.close();

  return true;
}

bool listCommands(
  const String& deviceName,
  std::vector<String>& commands) {
  commands.clear();

  File root = SPIFFS.open(CODE_DIR);

  if (!root)
    return false;

  String safeDevice = makeSafePathComponent(deviceName);

  String prefix =
    safeDevice + "_";

  File file = root.openNextFile();

  while (file) {
    String name = file.name();

    int slash =
      name.lastIndexOf('/');

    if (slash >= 0)
      name = name.substring(
        slash + 1);

    if (name.startsWith(prefix) && name.endsWith(".json")) {
      String cmd =
        name.substring(
          prefix.length());

      cmd.remove(
        cmd.length() - 5);

      cmd.replace("_", " ");

      commands.push_back(cmd);
    }

    file = root.openNextFile();
  }

  return true;
}

String makeCommandPath(
  const String& deviceName,
  const String& commandName) {
  String safeDevice = makeSafePathComponent(deviceName);
  String safeCommand = makeSafePathComponent(commandName);

  return String(CODE_DIR) + "/" + safeDevice + "_" + safeCommand + ".json";
}

bool saveCommand(
  const String& deviceName,
  const String& commandName,
  const IRCommand& command) {
  if (!isValidName(deviceName, MAX_DEVICE_NAME_LEN) ||
      !isValidName(commandName, MAX_COMMAND_NAME_LEN))
    return false;

  if (command.rawData.size() > MAX_RAW_SAMPLES)
    return false;

  String path =
    makeCommandPath(
      deviceName,
      commandName);

  File f = SPIFFS.open(path, "w");

  if (!f)
    return false;

  DynamicJsonDocument doc(
      4096 + command.rawData.size() * 6);

  doc["decoded"] = command.decoded;
  doc["protocol"] = command.protocol;
  doc["value"] = command.value;
  doc["bits"] = command.bits;
  doc["rawLen"] = command.rawLen;

  JsonArray raw =
    doc["rawData"].to<JsonArray>();

  for (auto v : command.rawData) {
    raw.add(v);
  }

  serializeJson(doc, f);

  f.close();

  return true;
}

bool loadCommand(
  const String& deviceName,
  const String& commandName,
  IRCommand& command) {
  String path =
    makeCommandPath(
      deviceName,
      commandName);

  File f = SPIFFS.open(path, "r");

  if (!f)
    return false;

  DynamicJsonDocument doc(
      4096 + MAX_RAW_SAMPLES * 6);

  if (deserializeJson(doc, f)) {
    f.close();
    return false;
  }

  command.decoded =
    doc["decoded"] | false;

  command.protocol =
    doc["protocol"] | "";

  command.value =
    doc["value"] | 0;

  command.bits =
    doc["bits"] | 0;

  command.rawLen =
    doc["rawLen"] | 0;

  command.rawData.clear();

  JsonArray raw =
    doc["rawData"].as<JsonArray>();

  for (JsonVariant v : raw) {
    command.rawData.push_back(
      v.as<uint16_t>());
  }

  f.close();

  return true;
}

bool deleteCommand(
  const String& deviceName,
  const String& commandName) {
  String path =
    makeCommandPath(
      deviceName,
      commandName);

  return SPIFFS.remove(path);
}

bool saveIRCode(
  const String& fileName,
  uint16_t* rawData,
  uint16_t rawLen) {
  String path =
    String(CODE_DIR) + "/" + fileName;

  File f = SPIFFS.open(path, "w");

  if (!f)
    return false;

  f.write(
    (uint8_t*)&rawLen,
    sizeof(rawLen));

  f.write(
    (uint8_t*)rawData,
    rawLen * sizeof(uint16_t));

  f.close();

  return true;
}

bool loadIRCode(
  const String& fileName,
  std::vector<uint16_t>& rawData) {
  rawData.clear();

  String path =
    String(CODE_DIR) + "/" + fileName;

  File f = SPIFFS.open(path, "r");

  if (!f)
    return false;

  if (f.size() < sizeof(uint16_t)) {
    f.close();
    return false;
  }

  uint16_t rawLen = 0;

  if (f.read(
        (uint8_t*)&rawLen,
        sizeof(rawLen)) != sizeof(rawLen)) {
    f.close();
    return false;
  }

  if (rawLen == 0 || rawLen > MAX_RAW_SAMPLES) {
    f.close();
    return false;
  }

  size_t expectedBytes =
    size_t(rawLen) * sizeof(uint16_t);

  if (f.size() - sizeof(uint16_t) < expectedBytes) {
    f.close();
    return false;
  }

  rawData.resize(rawLen);

  if (f.read(
        (uint8_t*)rawData.data(),
        expectedBytes) != expectedBytes) {
    f.close();
    return false;
  }

  f.close();

  return true;
}