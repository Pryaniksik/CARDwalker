#include <M5Cardputer.h>
#include <Preferences.h>
#include <math.h>

Preferences prefs;
uint32_t stepsCount = 0;
uint32_t sparksCount = 0;
float baseline = 9.8f;
bool armed = true;
uint32_t lastStepAt = 0;
uint32_t lastDrawAt = 0;
String serialLine;

static void saveStats() {
  prefs.putUInt("steps", stepsCount);
  prefs.putUInt("sparks", sparksCount);
}
static void sendSync() {
  Serial.printf("{\"steps\":%lu,\"sparks\":%lu}\n",
                (unsigned long)stepsCount, (unsigned long)sparksCount);
}
static void drawScreen() {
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
  d.print("USB: send SYNC | BMI270");
}
static void processSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      serialLine.trim();
      if (serialLine.equalsIgnoreCase("SYNC")) sendSync();
      serialLine = "";
    } else if (serialLine.length() < 48) serialLine += c;
    else serialLine = "";
  }
}
static void updatePedometer() {
  float ax = 0, ay = 0, az = 0;
  if (!M5Cardputer.Imu.getAccel(&ax, &ay, &az)) return;
  const float magnitude = sqrtf(ax * ax + ay * ay + az * az);
  baseline = baseline * 0.96f + magnitude * 0.04f;
  const float delta = fabsf(magnitude - baseline);
  const uint32_t now = millis();
  if (delta > 1.65f && armed && now - lastStepAt > 280) {
    stepsCount++;
    lastStepAt = now;
    armed = false;
    const uint32_t newSparks = stepsCount / 100;
    if (newSparks > sparksCount) {
      sparksCount = newSparks;
      M5Cardputer.Speaker.tone(1760, 55);
    }
    saveStats();
  }
  if (delta < 0.55f) armed = true;
}
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  Serial.begin(115200);
  prefs.begin("cardwalker", false);
  stepsCount = prefs.getUInt("steps", 0);
  sparksCount = prefs.getUInt("sparks", stepsCount / 100);
  drawScreen();
  Serial.println("CARDwalker ADV ready. Send SYNC.");
}
void loop() {
  M5Cardputer.update();
  processSerial();
  updatePedometer();
  if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
    auto keys = M5Cardputer.Keyboard.keys();
    if (!keys.empty()) drawScreen();
  }
  if (millis() - lastDrawAt > 1000) {
    lastDrawAt = millis();
    drawScreen();
  }
  delay(10);
}
