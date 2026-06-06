#include "ir_engine.h"
#include "config.h"

#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>
#include <functional>

IRrecv irrecv(IR_RECV_PIN);
decode_results results;

IRsend irsend1(IR_TX1_PIN);
IRsend irsend2(IR_TX2_PIN);

static bool learnMode = false;
static bool passThroughEnabled = true;

static uint32_t suppressUntil = 0;

static LearnResult learned;

static String lastInfo = "No activity";

static void sendToTarget(
  EmitterTarget target,
  std::function<void(IRsend&)> fn) {
  switch (target) {
    case EMITTER_TX1:
      fn(irsend1);
      break;

    case EMITTER_TX2:
      fn(irsend2);
      break;

    case EMITTER_BOTH:
      fn(irsend1);
      delay(20);
      fn(irsend2);
      break;
  }
}

bool irBegin() {
  irsend1.begin();
  irsend2.begin();

  irrecv.enableIRIn();

  Serial.println("IR Engine Ready");

  return true;
}

void startLearning() {
  learnMode = true;

  learned = LearnResult();

  Serial.println("Learning Mode Enabled");
}

bool learningActive() {
  return learnMode;
}

bool hasLearnedCode() {
  return learned.available;
}

LearnResult getLearnedCode() {
  return learned;
}

void setPassThrough(bool enabled) {
  passThroughEnabled = enabled;
}

bool getPassThrough() {
  return passThroughEnabled;
}

bool sendRawCode(
  const std::vector<uint16_t>& rawData,
  EmitterTarget target) {
  if (rawData.empty())
    return false;

  suppressUntil =
    millis() + IR_LOCKOUT_MS;

  sendToTarget(
    target,
    [&](IRsend& sender) {
      sender.sendRaw(
        rawData.data(),
        rawData.size(),
        DEFAULT_IR_FREQ);
    });

  return true;
}

bool sendDecodedCode(
  const String& protocol,
  uint64_t value,
  uint16_t bits,
  EmitterTarget target) {
  suppressUntil =
    millis() + IR_LOCKOUT_MS;

  bool supported = true;

  sendToTarget(
    target,
    [&](IRsend& sender) {
      if (protocol == "NEC") {
        sender.sendNEC(value, bits);
      } else if (protocol == "SONY") {
        sender.sendSony(value, bits);
      } else if (protocol == "SAMSUNG") {
        sender.sendSAMSUNG(value, bits);
      } else if (protocol == "LG") {
        sender.sendLG(value, bits);
      } else if (protocol == "JVC") {
        sender.sendJVC(value, bits, false);
      } else {
        supported = false;
      }
    });

  return supported;
}

bool fetchLearnedCode(
  std::vector<uint16_t>& rawData) {
  if (!learned.available)
    return false;

  rawData = learned.rawData;

  learned.available = false;

  return true;
}

String getLastIRInfo() {
  return lastInfo;
}

void irLoop() {
  if (millis() < suppressUntil)
    return;

  if (!irrecv.decode(&results))
    return;

  // Ignore NEC repeat frames and noise
  if (results.rawlen < 10) {
    irrecv.resume();
    return;
  }

  uint16_t rawLen = results.rawlen;

  if (rawLen > MAX_RAW_SAMPLES)
    rawLen = MAX_RAW_SAMPLES;

  std::vector<uint16_t> capture;

  capture.reserve(rawLen);

  for (uint16_t i = 0; i < rawLen; i++) {
    capture.push_back(
      (uint16_t)(results.rawbuf[i] * kRawTick));
  }

  String protocol =
    typeToString(results.decode_type);

  lastInfo =
    "RawLen=" + String(rawLen) + " Protocol=" + protocol;

  Serial.println(lastInfo);

  if (learnMode) {
    learned.available = true;

    learned.rawLen = rawLen;
    learned.rawData = capture;

    if (results.decode_type != UNKNOWN) {
      learned.decoded = true;

      learned.protocol = protocol;
      learned.value = results.value;
      learned.bits = results.bits;

      Serial.println(
        "Decoded IR Code Learned");

      Serial.print("Protocol: ");
      Serial.println(protocol);

      Serial.print("Value: 0x");
      char buffer[32];
      snprintf(buffer, sizeof(buffer), "%llX",
               (unsigned long long)results.value);
      Serial.println(buffer);

      Serial.print("Bits: ");
      Serial.println(results.bits);
    } else {
      learned.decoded = false;

      learned.protocol = "UNKNOWN";
      learned.value = 0;
      learned.bits = 0;

      Serial.println(
        "Raw IR Code Learned");
    }

    learnMode = false;
  } else if (passThroughEnabled) {
    sendRawCode(
      capture,
      EMITTER_BOTH);
  }

  irrecv.resume();
}