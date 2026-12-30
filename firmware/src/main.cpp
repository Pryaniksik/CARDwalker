#include <M5Cardputer.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>

Preferences prefs;
WebServer server(80);

constexpr float ALPHA_BASE = 0.045f;
constexpr float STEP_HIGH_TH = 0.28f;
constexpr float STEP_LOW_TH = 0.12f;
constexpr uint32_t STEP_MIN_MS = 320;
constexpr uint32_t IMU_INTERVAL_MS = 20;

uint32_t stepsCount = 0, sparksCount = 0;
float baseline = 1.0f, lastMagnitude = 1.0f, lastDelta = 0.0f;
bool imuInitialized = false, armed = true, diagnosticsScreen = false, wifiScreen = false;
uint32_t lastStepAt = 0, lastImuAt = 0, lastDrawAt = 0;
String serialLine, apSsid, apPin;
const char* AP_PASSWORD = "walkersync";

static String jsonStats() {
  return String("{\"steps\":") + String(stepsCount) + ",\"sparks\":" + String(sparksCount) + "}";
}
static void saveStats() {
  prefs.putUInt("steps", stepsCount);
  prefs.putUInt("sparks", sparksCount);
}
static void sendSync() { Serial.println(jsonStats()); }

static String portalHtml() {
  return R"HTML(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#090d0b"><title>CARDwalker Direct</title>
  <style>*{box-sizing:border-box}body{margin:0;padding:24px;background:#090d0b;color:#edf5ed;font:15px system-ui;max-width:620px;margin:auto}main{border:1px solid #304431;background:#111a14;border-radius:18px;padding:22px}h1{color:#b5ff79;margin:0 0 5px}p,small{color:#a5b4a7;line-height:1.55}.stats{display:flex;gap:12px}.stat{flex:1;background:#19251b;border:1px solid #304431;border-radius:12px;padding:14px}.stat b{display:block;font-size:26px;margin-top:5px}input{width:100%;padding:12px;border-radius:9px;border:1px solid #405543;background:#0b110d;color:white;margin:6px 0 12px}button{background:#b5ff79;color:#14200f;border:0;border-radius:9px;padding:12px 16px;font-weight:700;width:100%;margin:5px 0;cursor:pointer}.muted{background:#1b2a1e;color:#b5ff79;border:1px solid #405543}.notice{font-size:12px;margin-top:18px;color:#91a094}#msg{min-height:22px;color:#b5ff79}</style>
  <main><small>M5STACK CARDPUTER ADV · LOCAL ACCESS POINT</small><h1>CARDwalker Direct</h1><p>Connected directly to your Cardputer. No router or internet required.</p><div class="stats"><div class="stat">STEPS<b id="steps">—</b></div><div class="stat">SPARKS<b id="sparks">—</b></div></div><h3>Device PIN</h3><input id="pin" inputmode="numeric" maxlength="6" placeholder="Enter PIN shown on Cardputer"><button onclick="refresh()">Refresh device data</button><button class="muted" onclick="downloadStats()">Download stats JSON</button><h3>Set device statistics</h3><p>Choose a stats JSON exported from the CARDwalker website, or enter values manually. Values on the device will be replaced.</p><label>Load website backup JSON</label><input id="backup" type="file" accept="application/json,.json" onchange="loadBackup(event)"><label>Steps</label><input id="newSteps" type="number" min="0" max="4294967295"><label>Sparks</label><input id="newSparks" type="number" min="0" max="4294967295"><button onclick="restore()">Restore statistics to Cardputer</button><div id="msg"></div><p class="notice">Keep the PIN private. Anyone connected to this temporary Wi-Fi network can view the status page, but changing statistics requires the PIN. The hotspot has no internet access.</p></main>
  <script>let current={steps:0,sparks:0};async function api(path,opts={}){const r=await fetch(path,{...opts,headers:{'Content-Type':'application/json','X-CARDwalker-PIN':document.querySelector('#pin').value,...(opts.headers||{})}});if(!r.ok)throw Error(await r.text());return r.json()}async function refresh(){try{current=await api('/api/status');steps.textContent=current.steps.toLocaleString();sparks.textContent=current.sparks.toLocaleString();newSteps.value=current.steps;newSparks.value=current.sparks;msg.textContent='Device data loaded.'}catch(e){msg.textContent=e.message}}async function restore(){try{const x=await api('/api/stats',{method:'POST',body:JSON.stringify({steps:Number(newSteps.value),sparks:Number(newSparks.value)})});current=x;await refresh();msg.textContent='Statistics restored.'}catch(e){msg.textContent=e.message}}function loadBackup(e){const f=e.target.files&&e.target.files[0];if(!f)return;const r=new FileReader();r.onload=()=>{try{const x=JSON.parse(r.result);if(!Number.isFinite(Number(x.steps))||!Number.isFinite(Number(x.sparks)))throw Error('JSON needs numeric steps and sparks');newSteps.value=Number(x.steps);newSparks.value=Number(x.sparks);msg.textContent='Backup loaded. Enter PIN and restore.';}catch(err){msg.textContent=err.message}};r.readAsText(f)}function downloadStats(){const blob=new Blob([JSON.stringify({version:1,steps:current.steps,sparks:current.sparks},null,2)],{type:'application/json'});const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='cardwalker-device-stats.json';a.click();URL.revokeObjectURL(a.href)}refresh();</script></html>)HTML";
}

static void startAccessPoint() {
  uint32_t suffix = (uint32_t)(ESP.getEfuseMac() & 0xFFFF);
  char name[24]; snprintf(name, sizeof(name), "CARDwalker-%04X", (unsigned)suffix);
  apSsid = name;
  uint32_t pin = esp_random() % 900000 + 100000;
  apPin = String(pin);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid.c_str(), AP_PASSWORD);
  server.on("/", HTTP_GET, [](){ server.send(200, "text/html; charset=utf-8", portalHtml()); });
  server.on("/api/status", HTTP_GET, [](){ server.send(200, "application/json", jsonStats()); });
  server.on("/api/stats", HTTP_POST, [](){
    if (server.header("X-CARDwalker-PIN") != apPin) { server.send(403, "application/json", "{\"error\":\"Invalid device PIN\"}"); return; }
    String body = server.arg("plain");
    int si = body.indexOf("\"steps\""), pi = body.indexOf("\"sparks\"");
    if (si < 0 || pi < 0) { server.send(400, "application/json", "{\"error\":\"Expected steps and sparks\"}"); return; }
    auto readNumber = [&body](int key) -> long long {
      int colon = body.indexOf(':', key); if (colon < 0) return -1;
      int start = colon + 1; while (start < (int)body.length() && body[start] == ' ') start++;
      int end = start; while (end < (int)body.length() && isDigit(body[end])) end++;
      if (end == start) return -1;
      return body.substring(start, end).toInt();
    };
    long long s = readNumber(si), p = readNumber(pi);
    if (s < 0 || p < 0 || s > 4294967295LL || p > 4294967295LL) { server.send(400, "application/json", "{\"error\":\"Invalid numeric values\"}"); return; }
    stepsCount = (uint32_t)s; sparksCount = (uint32_t)p; saveStats();
    server.send(200, "application/json", jsonStats());
  });
  const char* headers[] = {"X-CARDwalker-PIN"}; server.collectHeaders(headers, 1);
  server.begin();
}

static void drawPetScreen() {
  auto &d = M5Cardputer.Display; d.fillScreen(TFT_BLACK);
  d.setTextColor(TFT_GREEN, TFT_BLACK); d.setTextSize(2); d.setCursor(8, 8); d.print("CARDWALKER");
  d.drawFastHLine(8, 31, 224, TFT_DARKGREEN);
  d.setTextColor(TFT_WHITE, TFT_BLACK); d.setTextSize(1); d.setCursor(8, 43); d.print("POCKET COMPANION / ADV");
  d.setTextColor(TFT_CYAN, TFT_BLACK); d.setTextSize(2); d.setCursor(8, 62); d.printf("STEPS %lu", (unsigned long)stepsCount); d.setCursor(8, 86); d.printf("SPARKS %lu", (unsigned long)sparksCount);
  d.setTextColor(TFT_YELLOW, TFT_BLACK); d.setTextSize(1); d.setCursor(8, 116); d.print("D: DIAG | W: WIFI");
}
static void drawDiagnosticsScreen() {
  auto &d = M5Cardputer.Display; d.fillScreen(TFT_BLACK); d.setTextColor(TFT_GREEN, TFT_BLACK); d.setTextSize(2); d.setCursor(8, 8); d.print("IMU DIAGNOSTICS"); d.drawFastHLine(8, 31, 224, TFT_DARKGREEN);
  d.setTextSize(1); d.setTextColor(TFT_WHITE, TFT_BLACK); d.setCursor(8, 42); d.printf("MAG:   %.3f g", lastMagnitude); d.setCursor(8, 58); d.printf("BASE:  %.3f g", baseline); d.setCursor(8, 74); d.printf("DELTA: %.3f g", lastDelta); d.setCursor(8, 94); d.printf("STEPS: %lu", (unsigned long)stepsCount); d.setCursor(8, 108); d.setTextColor(armed ? TFT_GREEN : TFT_YELLOW, TFT_BLACK); d.printf("DETECTOR: %s", armed ? "ARMED" : "WAIT"); d.setCursor(8, 122); d.print(imuInitialized ? "IMU: ONLINE | D: BACK" : "IMU: INIT | D: BACK");
}
static void drawWifiScreen() {
  auto &d = M5Cardputer.Display; d.fillScreen(TFT_BLACK); d.setTextColor(TFT_GREEN, TFT_BLACK); d.setTextSize(2); d.setCursor(8, 8); d.print("DIRECT SYNC"); d.drawFastHLine(8, 31, 224, TFT_DARKGREEN);
  d.setTextSize(1); d.setTextColor(TFT_WHITE, TFT_BLACK); d.setCursor(8, 43); d.printf("SSID: %s", apSsid.c_str()); d.setCursor(8, 59); d.printf("PASS: %s", AP_PASSWORD); d.setCursor(8, 75); d.printf("PIN: %s", apPin.c_str()); d.setCursor(8, 91); d.print("OPEN: 192.168.4.1"); d.setCursor(8, 111); d.setTextColor(TFT_YELLOW, TFT_BLACK); d.print("D/W: BACK TO HOME");
}
static void drawScreen() { if (wifiScreen) drawWifiScreen(); else if (diagnosticsScreen) drawDiagnosticsScreen(); else drawPetScreen(); }

static void processSerial() {
  while (Serial.available()) { char c = (char)Serial.read(); if (c == '\n' || c == '\r') { serialLine.trim(); if (serialLine.equalsIgnoreCase("SYNC")) sendSync(); serialLine = ""; } else if (serialLine.length() < 48) serialLine += c; else serialLine = ""; }
}
static void processKeyboard() {
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
  auto keys = M5Cardputer.Keyboard.keysState();
  for (auto key : keys.word) {
    if (key == 'd' || key == 'D') { diagnosticsScreen = !diagnosticsScreen; wifiScreen = false; drawScreen(); break; }
    if (key == 'w' || key == 'W') { wifiScreen = !wifiScreen; diagnosticsScreen = false; drawScreen(); break; }
  }
}
static void updatePedometer() {
  float ax = 0, ay = 0, az = 0; if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
  float magnitude = sqrtf(ax * ax + ay * ay + az * az); lastMagnitude = magnitude;
  if (!imuInitialized) { if (magnitude > 0.2f && magnitude < 3.0f) { baseline = magnitude; lastDelta = 0; imuInitialized = true; } return; }
  float delta = fabsf(magnitude - baseline); lastDelta = delta; uint32_t now = millis();
  if (armed) {
    if (delta >= STEP_HIGH_TH && (now - lastStepAt) >= STEP_MIN_MS) {
      stepsCount++; lastStepAt = now; armed = false;
      uint32_t newSparks = stepsCount / 100; if (newSparks > sparksCount) { sparksCount = newSparks; M5Cardputer.Speaker.tone(1760, 55); }
      saveStats();
    } else if (delta <= STEP_LOW_TH) baseline += ALPHA_BASE * (magnitude - baseline);
  } else if (delta <= STEP_LOW_TH) { armed = true; baseline += ALPHA_BASE * (magnitude - baseline); }
}

void setup() {
  auto cfg = M5.config(); M5Cardputer.begin(cfg); Serial.begin(115200);
  prefs.begin("cardwalker", false); stepsCount = prefs.getUInt("steps", 0); sparksCount = prefs.getUInt("sparks", stepsCount / 100);
  startAccessPoint(); drawScreen(); Serial.println("CARDwalker ADV Direct Sync ready. Send SYNC.");
}
void loop() {
  M5Cardputer.update(); processKeyboard(); processSerial(); server.handleClient();
  uint32_t now = millis(); if (now - lastImuAt >= IMU_INTERVAL_MS) { lastImuAt = now; updatePedometer(); }
  uint32_t redrawInterval = (diagnosticsScreen || wifiScreen) ? 1000 : 1000;
  if (now - lastDrawAt >= redrawInterval) { lastDrawAt = now; drawScreen(); }
  delay(1);
}
