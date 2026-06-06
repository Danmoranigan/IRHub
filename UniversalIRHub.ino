#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <SPIFFS.h>

#include "config.h"
#include "storage.h"
#include "ir_engine.h"
#include "webui.h"

WebServer server(WEB_PORT);

static uint32_t lastApiRequest = 0;

bool isRateLimited(){ uint32_t now=millis(); if(now-lastApiRequest<API_RATE_LIMIT_MS){ server.send(429,"text/plain","Rate limited"); return true;} lastApiRequest=now; return false; }

// =====================================================
// Helpers
// =====================================================

void sendText(const String& text) {
  server.send(
    200,
    "text/plain",
    text);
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

static bool isValidEmitter(
    const String& emitter)
{
  return emitter == "TX1" ||
         emitter == "TX2" ||
         emitter == "BOTH";
}


static bool requireAuth()
{
  if (!server.authenticate(WEB_USERNAME, WEB_PASSWORD)) {
    server.requestAuthentication();
    return false;
  }
  return true;
}

static void sendJsonError(int code, const String& msg)
{
  server.send(code, "application/json",
              "{\"success\":false,\"error\":\"" + msg + "\"}");
}


// =====================================================
// Web UI
// =====================================================

void handleRoot() {
  server.send(
    200,
    "text/html",
    INDEX_HTML);
}

void handleStatus() {
  String json = "{";

  json += "\"ip\":\"";
  json += WiFi.localIP().toString();
  json += "\",";

  json += "\"rssi\":";
  json += String(WiFi.RSSI());
  json += ",";

  json += "\"uptime\":";
  json += String(millis());

  json += "}";

  server.send(
    200,
    "application/json",
    json);
}

// =====================================================
// Device Manager


void handleRoute() {
  String uri = server.uri();

  if (uri.startsWith("/remote/")) {
    server.send(200, "text/html", INDEX_HTML);
    return;
  }

  server.send(404, "text/plain", "Not Found");
}


// =====================================================

void handleAddDevice() {
  if (!requireAuth()) return;
  if (isRateLimited()) return;
  if (!server.hasArg("name") || !server.hasArg("emitter")) {
    server.send(
      400,
      "text/plain",
      "Missing parameters");
    return;
  }

  String name =
    server.arg("name");

  String emitter =
    server.arg("emitter");

  name.trim();
  emitter.trim();

  if (!isValidName(name, MAX_DEVICE_NAME_LEN) ||
      !isValidEmitter(emitter)) {
    server.send(
      400,
      "text/plain",
      "Invalid device name or emitter");
    return;
  }

  if (addDevice(name, emitter)) {
    sendText(
      "Device added");
  } else {
    sendText(
      "Failed");
  }
}

// =====================================================
// Learning
// =====================================================

void handleLearnStart() {
  if (!requireAuth()) return;
  if (isRateLimited()) return;
  startLearning();

  sendText(
    "Learning started. Press remote button.");
}

void handleLearnStatus() {
  if (!hasLearnedCode()) {
    sendText(
      "No learned code available");
    return;
  }

  const LearnResult& code =
    getLearnedCode();

  String result;

  result += "Decoded: ";
  result += code.decoded ? "YES" : "NO";
  result += "\n";

  result += "Protocol: ";
  result += code.protocol;
  result += "\n";

  result += "Bits: ";
  result += String(code.bits);
  result += "\n";

  result += "Value: ";
  char valueBuffer[32]; snprintf(valueBuffer,sizeof(valueBuffer),"%llu",(unsigned long long)code.value); result += valueBuffer;
  result += "\n";

  result += "RawLen: ";
  result += String(code.rawLen);

  sendText(result);
}

void handleCommandSave() {
  if (!requireAuth()) return;
  if (isRateLimited()) return;
  if (!server.hasArg("device") || !server.hasArg("command")) {
    server.send(400, "text/plain",
                "Missing parameters");
    return;
  }

  String device = server.arg("device");
  String command = server.arg("command");

  device.trim();
  command.trim();

  if (!isValidName(device, MAX_DEVICE_NAME_LEN) ||
      !isValidName(command, MAX_COMMAND_NAME_LEN)) {
    server.send(400, "text/plain",
                "Invalid device or command name");
    return;
  }

  if (!hasLearnedCode()) {
    server.send(400, "text/plain",
                "No learned code");
    return;
  }

  const LearnResult& learnedCode =
    getLearnedCode();

  IRCommand cmd;

  cmd.decoded = learnedCode.decoded;
  cmd.protocol = learnedCode.protocol;
  cmd.value = learnedCode.value;
  cmd.bits = learnedCode.bits;
  cmd.rawLen = learnedCode.rawLen;
  cmd.rawData = learnedCode.rawData;

  if (saveCommand(
        server.arg("device"),
        server.arg("command"),
        cmd)) {
    sendText("Command saved");
  } else {
    sendText("Save failed");
  }
}

void handleCommandSend() {
  if (!requireAuth()) return;
  if (isRateLimited()) return;
  if (!server.hasArg("device") || !server.hasArg("command")) {
    server.send(400, "text/plain",
                "Missing parameters");
    return;
  }

  String device = server.arg("device");
  String command = server.arg("command");

  device.trim();
  command.trim();

  if (!isValidName(device, MAX_DEVICE_NAME_LEN) ||
      !isValidName(command, MAX_COMMAND_NAME_LEN)) {
    server.send(400, "text/plain",
                "Invalid device or command name");
    return;
  }

  IRCommand cmd;

  if (!loadCommand(
        device,
        command,
        cmd)) {
    sendText("Command not found");
    return;
  }

  String emitter;

  if (!getDeviceEmitter(device, emitter)) {
    sendText("Device emitter config not found");
    return;
  }

  EmitterTarget target = EMITTER_BOTH;

  if (emitter == "TX1") {
    target = EMITTER_TX1;
  } else if (emitter == "TX2") {
    target = EMITTER_TX2;
  } else if (emitter == "BOTH") {
    target = EMITTER_BOTH;
  }

  bool result = false;

  if (cmd.decoded) {
    result = sendDecodedCode(
      cmd.protocol,
      cmd.value,
      cmd.bits,
      target);
  } else {
    result = sendRawCode(
      cmd.rawData,
      target);
  }

  sendText(
    result ? "Command sent" : "Send failed");
}

void handleCommandDelete() {
  if (!requireAuth()) return;
  if (isRateLimited()) return;
  if (!server.hasArg("device") || !server.hasArg("command")) {
    server.send(400, "text/plain",
                "Missing parameters");
    return;
  }

  String device = server.arg("device");
  String command = server.arg("command");

  device.trim();
  command.trim();

  if (!isValidName(device, MAX_DEVICE_NAME_LEN) ||
      !isValidName(command, MAX_COMMAND_NAME_LEN)) {
    server.send(400, "text/plain",
                "Invalid device or command name");
    return;
  }

  if (deleteCommand(
        device,
        command)) {
    sendText("Deleted");
  } else {
    sendText("Delete failed");
  }
}

void handleDeviceList() {
  std::vector<String> devices;

  if (!listDevices(devices)) {
    server.send(500,
                "application/json",
                "[]");
    return;
  }

  String json = "[";

  for (size_t i = 0;
       i < devices.size();
       i++) {
    if (i)
      json += ",";

    json += "\"";
    json += devices[i];
    json += "\"";
  }

  json += "]";

  server.send(
    200,
    "application/json",
    json);
}

void handleCommandList() {
  if (!server.hasArg("device")) {
    server.send(
      400,
      "application/json",
      "[]");
    return;
  }

  String device = server.arg("device");
  device.trim();

  if (!isValidName(device, MAX_DEVICE_NAME_LEN)) {
    server.send(
      400,
      "application/json",
      "[]");
    return;
  }

  std::vector<String> commands;

  if (!listCommands(
        device,
        commands)) {
    server.send(
      500,
      "application/json",
      "[]");
    return;
  }

  String json = "[";

  for (size_t i = 0;
       i < commands.size();
       i++) {
    if (i)
      json += ",";

    json += "\"";
    json += commands[i];
    json += "\"";
  }

  json += "]";

  server.send(
    200,
    "application/json",
    json);
}

// =====================================================
// Pass Through
// =====================================================

void handlePassOn() {
  if (!requireAuth()) return;
  setPassThrough(true);

  sendText(
    "Pass-through enabled");
}

void handlePassOff() {
  if (!requireAuth()) return;
  setPassThrough(false);

  sendText(
    "Pass-through disabled");
}

// =====================================================
// Reboot
// =====================================================

void handleReboot() {
  if (!requireAuth()) return;
  if (isRateLimited()) return;
  sendText(
    "Rebooting...");

  delay(1000);

  ESP.restart();
}

// =====================================================
// WiFi
// =====================================================

void connectWiFi() {
  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);

  WiFi.begin(
    WIFI_SSID,
    WIFI_PASS);

  Serial.print("Connecting");

  uint32_t wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 30000) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  if (WiFi.status() == WL_CONNECTED) Serial.println(WiFi.localIP());
  else Serial.println("WiFi timeout");
}

// =====================================================
// Setup
// =====================================================



void handleDeleteDevice()
{
    if (!requireAuth()) return;
    if (isRateLimited()) return;
    String name = server.arg("name");

    Serial.println("=== DELETE DEVICE ===");
    Serial.print("Received: ");
    Serial.println(name);

    bool result = removeDevice(name);

    Serial.print("removeDevice returned: ");
    Serial.println(result ? "TRUE" : "FALSE");

    server.send(
        result ? 200 : 500,
        "text/plain",
        result ? "Device deleted" : "Delete failed"
    );
}

void setup() {
  Serial.begin(115200);

  connectWiFi();

  if (!storageBegin()) {
    Serial.println();
    Serial.println(
      "SPIFFS FAILED");

    while (true) {
      delay(1000);
    }
  }

  if (!MDNS.begin(HOSTNAME)) {
    Serial.println(
      "mDNS failed");
  }

  irBegin();

  server.on(
    "/",
    HTTP_GET,
    handleRoot);

  server.onNotFound(handleRoute);

  server.on(
    "/api/status",
    HTTP_GET,
    handleStatus);

  server.on(
    "/api/device/add",
    HTTP_GET,
    handleAddDevice);

  server.on("/api/device/delete", HTTP_POST, handleDeleteDevice);

  server.on(
    "/api/learn/start",
    HTTP_GET,
    handleLearnStart);

  server.on(
    "/api/learn/status",
    HTTP_GET,
    handleLearnStatus);

  server.on(
    "/api/passthrough/on",
    HTTP_GET,
    handlePassOn);

  server.on(
    "/api/passthrough/off",
    HTTP_GET,
    handlePassOff);

  server.on(
    "/api/reboot",
    HTTP_POST,
    handleReboot);

  server.on(
    "/api/command/save",
    HTTP_GET,
    handleCommandSave);

  server.on(
    "/api/command/send",
    HTTP_GET,
    handleCommandSend);

  server.on(
    "/api/command/delete",
    HTTP_POST,
    handleCommandDelete);

  server.on(
    "/api/device/list",
    HTTP_GET,
    handleDeviceList);

  server.on(
    "/api/command/list",
    HTTP_GET,
    handleCommandList);


  server.begin();

  Serial.println(
    "Server started");
}

// =====================================================
// Loop
// =====================================================

void loop() {
  server.handleClient();

  irLoop();
}