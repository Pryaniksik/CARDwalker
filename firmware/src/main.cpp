#include <M5Cardputer.h>
#include <Preferences.h>
#include <math.h>

Preferences prefs;

constexpr float ALPHA_BASE = 0.045f;
constexpr float STEP_HIGH_TH = 0.28f; // Experimental; calibrate on device.
constexpr float STEP_LOW_TH = 0.12f;
constexpr uint32_t STEP_MIN_MS = 320;
constexpr uint32_t IMU_INTERVAL_MS = 20; // 50 Hz

uint32_t stepsCount = 0;
uint32_t sparksCount = 0;
float baseline = 1.0f;
float lastMagnitude = 1.0f;
float lastDelta = 0.0f;
bool imuInitialized = false;
bool armed = true;
bool diagnosticsScreen = false;
uint32_t lastStepAt = 0;
uint32_t lastImuAt = 0;
uint32_t lastDrawAt = 0;
String serialLine;

static void saveStats() {
  prefs.putUInt("steps", stepsCount);
  prefs.putUInt("sparks", sparksCount);
}

static void sendSync() {
  Serial.printf("{\\"steps\\":%lu,\\"sparks\\":%lu}\\n",
                (unsigned long)stepsCount, (unsigned long)sparksCount);
}

static void drawPetScreen() {
  auto &d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setTextSize(2);
  d.setCursor(8, 8);
  d.print("CARDWALKER");
  d.drawFastHLine(8, 31, 224, TFT_DARKGREEN);
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setTextSize(1);
  d.setCursor(8, 43);
  d.print("POCKET COMPANION / ADV");
  d.setTextColor(TFT_CYAN, TFT_BLACK);
  d.setTextSize(2);
  d.setCursor(8, 62);
  d.printf("STEPS %lu", (unsigned long)stepsCount);
  d.setCursor(8, 86);
  d.printf("SPARKS %lu", (unsigned long)sparksCount);
  d.setTextColor(TFT_YELLOW, TFT_BLACK);
  d.setTextSize(1);
  d.setCursor(8, 116);
  d.print("D: DIAGNOSTICS | USB: SYNC");
}

static void drawDiagnosticsScreen() {
  auto &d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setTextSize(2);
  d.setCursor(8, 8);
  d.print("IMU DIAGNOSTICS");
  d.drawFastHLine(8, 31, 224, TFT_DARKGREEN);
  d.setTextSize(1);
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setCursor(8, 42);
  d.printf("MAG:   %.3f g", lastMagnitude);
  d.setCursor(8, 58);
  d.printf("BASE:  %.3f g", baseline);
  d.setCursor(8, 74);
  d.printf("DELTA: %.3f g", lastDelta);
  d.setCursor(8, 94);
  d.printf("STEPS: %lu", (unsigned long)stepsCount);
  d.setCursor(8, 108);
  d.setTextColor(armed ? TFT_GREEN : TFT_YELLOW, TFT_BLACK);
  d.printf("DETECTOR: %s", armed ? "ARMED" : "WAIT");
  d.setTextColor(armed ? TFT_GREEN : TFT_YELLOW, TFT_BLACK);
  d.setCursor(8, 122);
  d.print(imuInitialized ? "IMU: ONLINE | D: BACK" : "IMU: INIT | D: BACK");
}

static void drawScreen() {
  if (diagnosticsScreen) drawDiagnosticsScreen();
  else drawPetScreen();
}

static void processSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\\n' || c == '\\r') {
      serialLine.trim();
      if (serialLine.equalsIgnoreCase("SYNC")) sendSync();
      serialLine = "";
    } else if (serialLine.length() < 48) {
      serialLine += c;
    } else {
      serialLine = "";
    }
  }
}

static void processKeyboard() {
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
  auto keys = M5Cardputer.Keyboard.keysState();
  for (auto key : keys.word) {
    if (key == 'd' || key == 'D') {
      diagnosticsScreen = !diagnosticsScreen;
      drawScreen();
      break;
    }
  }
}

static void updatePedometer() {
  float ax = 0.0f, ay = 0.0f, az = 0.0f;
  if (!M5.Imu.getAccel(&ax, &ay, &az)) return;

  const float magnitude = sqrtf(ax * ax + ay * ay + az * az);
  lastMagnitude = magnitude;

  // Initialize from the first plausible sample; never create a startup step.
  if (!imuInitialized) {
    if (magnitude > 0.2f && magnitude < 3.0f) {
      baseline = magnitude;
      lastDelta = 0.0f;
      imuInitialized = true;
    }
    return;
  }

  const float delta = fabsf(magnitude - baseline);
  lastDelta = delta;
  const uint32_t now = millis();

  if (armed) {
    if (delta >= STEP_HIGH_TH && (now - lastStepAt) >= STEP_MIN_MS) {
      stepsCount++;
      lastStepAt = now;
      armed = false;

      const uint32_t newSparks = stepsCount / 100;
      if (newSparks > sparksCount) {
        sparksCount = newSparks;
        M5Cardputer.Speaker.tone(1760, 55);
      }
      saveStats();
    } else if (delta <= STEP_LOW_TH) {
      // Adapt the gravity baseline only while the signal is near rest.
      baseline += ALPHA_BASE * (magnitude - baseline);
    }
  } else if (delta <= STEP_LOW_TH) {
    armed = true;
    baseline += ALPHA_BASE * (magnitude - baseline);
  }
}

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  Serial.begin(115200);
  prefs.begin("cardwalker", false);
  stepsCount = prefs.getUInt("steps", 0);
  sparksCount = prefs.getUInt("sparks", stepsCount / 100);
  drawScreen();
  Serial.println("CARDwalker ADV v0.2 ready. Send SYNC.");
}

void loop() {
  M5Cardputer.update();
  processKeyboard();
  processSerial();

  const uint32_t now = millis();
  if (now - lastImuAt >= IMU_INTERVAL_MS) {
    lastImuAt = now;
    updatePedometer();
  }

  const uint32_t redrawInterval = diagnosticsScreen ? 200 : 1000;
  if (now - lastDrawAt >= redrawInterval) {
    lastDrawAt = now;
    drawScreen();
  }
  delay(1);
}
