// Sterownik CO - krzywa grzewcza, wyjscie 0-10V dla silownika Danfoss (AME...)
// Plytka: sterownik_co (KiCad) + ESP32-DevKitC V4 (38 pin), Arduino IDE / ESP32 core 2.x lub 3.x
//
// Piny:
//   IO25 (DAC1)  -> LM358 x3.1 -> Y (0-10V)
//   IO34 (ADC1)  <- NTC zewnetrzny 10k B3950, podciaganie 33k
//   IO35 (ADC1)  <- NTC zasilania CO 10k B3950, podciaganie 4k7
//   IO39 (ADC1)  <- 3V3 / 2 (korekcja pomiaru)
//   IO4          -> LED statusu
//   IO23,IO22,IO21,IO19,IO18,IO17,IO16 -> ULN2003A -> POMPA1..POMPA7 (przekazniki 24V DC, zacisk J8: +24V, P1..P7)
//
// Regulacja:
//   T_zadana = T_pokoj + przesuniecie + nachylenie * (T_pokoj - T_zew), ograniczona do [T_min, T_max]
//   PI na temperaturze zasilania CO -> otwarcie zaworu 0..100 % -> napiecie Y
//   Powyzej T_lato zawor zamkniety. Przerwa czujnika -> tryb awaryjny (stale otwarcie).
//
// WWW:  http://<ip>/        - stan (JSON)
//       http://<ip>/set?nachylenie=1.4&przesuniecie=0&pokoj=21&tmax=75&tmin=25&lato=17&kp=4&ti=180&tryb=2
//       (tryb: 0 = 0-10V, 2 = 2-10V - ustaw zgodnie z DIP silownika)
//       http://<ip>/pompa?nr=2&stan=1   - pompa 2 wlaczona (stan: 0 wyl, 1 zal, 2 auto)
//       Tryb auto: pompa pracuje, gdy krzywa grzewcza jest aktywna (ponizej progu lato) i czujniki sa sprawne.
//       Domyslnie POMPA1 = auto (pompa obiegu CO), pozostale = wylaczone.

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <math.h>

const char* WIFI_SSID = "TWOJA_SIEC";
const char* WIFI_PASS = "HASLO";

const int PIN_DAC = 25;
const int PIN_T_ZEW = 34;
const int PIN_T_CO = 35;
const int PIN_V33 = 39;
const int PIN_LED = 4;
const int PUMP_COUNT = 7;
const int PIN_PUMP[PUMP_COUNT] = {23, 22, 21, 19, 18, 17, 16};   // POMPA1..POMPA7
const uint32_t PUMP_MIN_SWITCH_MS = 60000;                       // min. 60 s miedzy przelaczeniami tej samej pompy

const float R_PULL_ZEW = 33000.0;
const float R_PULL_CO = 4700.0;
const float NTC_R25 = 10000.0;
const float NTC_BETA = 3950.0;
const float OUT_GAIN = 3.1;          // 1 + 21k/10k
const float LOAD_FACTOR = 24.0 / 24.1; // 100R szeregowo / 24k wejscie Y silownika

struct Settings {
  float slope = 1.4;       // nachylenie krzywej
  float shift = 0.0;       // przesuniecie rownolegle [K]
  float room = 21.0;       // temperatura pokojowa zadana
  float tMax = 75.0;       // max temp zasilania
  float tMin = 25.0;       // min temp zasilania
  float summer = 17.0;     // wylaczenie lato (T_zew)
  float kp = 4.0;          // [%/K]
  float ti = 180.0;        // czas zdwojenia [s]
  int mode = 2;            // 0: 0-10V, 2: 2-10V
  float failsafe = 30.0;   // otwarcie awaryjne [%]
} cfg;

Preferences prefs;
WebServer server(80);

float tOutFiltered = NAN;
float tSupply = NAN;
float tTarget = NAN;
float valvePercent = 0;
float integral = 0;
float outVolts = 0;
bool sensorFault = false;
uint8_t pumpMode[PUMP_COUNT] = {2, 0, 0, 0, 0, 0, 0};   // 0 wyl, 1 zal, 2 auto
bool pumpOn[PUMP_COUNT] = {false};
uint32_t pumpChanged[PUMP_COUNT] = {0};
bool heatingActive = false;

float readMilliVolts(int pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 32; i++) {
    sum += analogReadMilliVolts(pin);
  }
  return sum / 32.0;
}

// Pomiar ratiometryczny: R_ntc = R_pull * V / (V33 - V)
float readNtc(int pin, float rPull, float v33) {
  float v = readMilliVolts(pin);
  if (v < 30 || v > v33 - 30) {
    return NAN;                       // zwarcie lub przerwa czujnika
  }
  float r = rPull * v / (v33 - v);
  float kelvin = 1.0 / (log(r / NTC_R25) / NTC_BETA + 1.0 / 298.15);
  return kelvin - 273.15;
}

float heatingCurve(float tOut) {
  float t = cfg.room + cfg.shift + cfg.slope * (cfg.room - tOut);
  return constrain(t, cfg.tMin, cfg.tMax);
}

void writeValve(float percent) {
  percent = constrain(percent, 0, 100);
  float vMin = (cfg.mode == 2) ? 2.0 : 0.0;
  outVolts = vMin + (10.0 - vMin) * percent / 100.0;
  float dacVolts = outVolts / (OUT_GAIN * LOAD_FACTOR);
  int code = (int)lround(dacVolts / 3.3 * 255.0);   // DAC ESP32 jest nieliniowy przy krancach - skalibruj multimetrem
  dacWrite(PIN_DAC, constrain(code, 0, 255));
}

void loadSettings() {
  prefs.begin("co", true);
  cfg.slope = prefs.getFloat("slope", cfg.slope);
  cfg.shift = prefs.getFloat("shift", cfg.shift);
  cfg.room = prefs.getFloat("room", cfg.room);
  cfg.tMax = prefs.getFloat("tmax", cfg.tMax);
  cfg.tMin = prefs.getFloat("tmin", cfg.tMin);
  cfg.summer = prefs.getFloat("summer", cfg.summer);
  cfg.kp = prefs.getFloat("kp", cfg.kp);
  cfg.ti = prefs.getFloat("ti", cfg.ti);
  cfg.mode = prefs.getInt("mode", cfg.mode);
  for (int i = 0; i < PUMP_COUNT; i++) {
    char key[8];
    snprintf(key, sizeof(key), "p%d", i + 1);
    pumpMode[i] = prefs.getUChar(key, pumpMode[i]);
  }
  prefs.end();
}

void saveSettings() {
  prefs.begin("co", false);
  prefs.putFloat("slope", cfg.slope);
  prefs.putFloat("shift", cfg.shift);
  prefs.putFloat("room", cfg.room);
  prefs.putFloat("tmax", cfg.tMax);
  prefs.putFloat("tmin", cfg.tMin);
  prefs.putFloat("summer", cfg.summer);
  prefs.putFloat("kp", cfg.kp);
  prefs.putFloat("ti", cfg.ti);
  prefs.putInt("mode", cfg.mode);
  for (int i = 0; i < PUMP_COUNT; i++) {
    char key[8];
    snprintf(key, sizeof(key), "p%d", i + 1);
    prefs.putUChar(key, pumpMode[i]);
  }
  prefs.end();
}

void updatePumps() {
  for (int i = 0; i < PUMP_COUNT; i++) {
    bool want = (pumpMode[i] == 1) || (pumpMode[i] == 2 && heatingActive);
    if (want != pumpOn[i] && (millis() - pumpChanged[i] >= PUMP_MIN_SWITCH_MS || pumpChanged[i] == 0)) {
      pumpOn[i] = want;
      pumpChanged[i] = millis();
      digitalWrite(PIN_PUMP[i], want ? HIGH : LOW);
    }
  }
}

void handlePump() {
  int nr = server.arg("nr").toInt();
  int state = server.arg("stan").toInt();
  if (nr < 1 || nr > PUMP_COUNT || state < 0 || state > 2) {
    server.send(400, "text/plain", "nr=1..7, stan=0/1/2");
    return;
  }
  pumpMode[nr - 1] = state;
  pumpChanged[nr - 1] = 0;                    // reczna zmiana dziala od razu
  saveSettings();
  updatePumps();
  server.send(200, "application/json", statusJson());
}

String statusJson() {
  char buffer[768];
  snprintf(buffer, sizeof(buffer),
           "{\"t_zew\":%.1f,\"t_co\":%.1f,\"t_zadana\":%.1f,\"zawor_proc\":%.1f,\"y_volt\":%.2f,"
           "\"awaria\":%s,\"nachylenie\":%.2f,\"przesuniecie\":%.1f,\"pokoj\":%.1f,\"tmin\":%.1f,"
           "\"tmax\":%.1f,\"lato\":%.1f,\"kp\":%.2f,\"ti\":%.0f,\"tryb\":%d}",
           tOutFiltered, tSupply, tTarget, valvePercent, outVolts, sensorFault ? "true" : "false",
           cfg.slope, cfg.shift, cfg.room, cfg.tMin, cfg.tMax, cfg.summer, cfg.kp, cfg.ti, cfg.mode);
  String out(buffer);
  out.remove(out.length() - 1);
  out += ",\"pompy\":[";
  for (int i = 0; i < PUMP_COUNT; i++) {
    out += "{\"nr\":" + String(i + 1) + ",\"tryb\":" + String(pumpMode[i]) + ",\"zal\":" + (pumpOn[i] ? "true" : "false") + "}";
    if (i < PUMP_COUNT - 1) {
      out += ",";
    }
  }
  out += "]}";
  return out;
}

void handleSet() {
  if (server.hasArg("nachylenie")) cfg.slope = constrain(server.arg("nachylenie").toFloat(), 0.1, 4.0);
  if (server.hasArg("przesuniecie")) cfg.shift = constrain(server.arg("przesuniecie").toFloat(), -15, 15);
  if (server.hasArg("pokoj")) cfg.room = constrain(server.arg("pokoj").toFloat(), 10, 28);
  if (server.hasArg("tmax")) cfg.tMax = constrain(server.arg("tmax").toFloat(), 30, 95);
  if (server.hasArg("tmin")) cfg.tMin = constrain(server.arg("tmin").toFloat(), 10, 60);
  if (server.hasArg("lato")) cfg.summer = constrain(server.arg("lato").toFloat(), 5, 30);
  if (server.hasArg("kp")) cfg.kp = constrain(server.arg("kp").toFloat(), 0.1, 50);
  if (server.hasArg("ti")) cfg.ti = constrain(server.arg("ti").toFloat(), 10, 3600);
  if (server.hasArg("tryb")) cfg.mode = (server.arg("tryb").toInt() == 2) ? 2 : 0;
  saveSettings();
  server.send(200, "application/json", statusJson());
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  for (int i = 0; i < PUMP_COUNT; i++) {
    pinMode(PIN_PUMP[i], OUTPUT);
    digitalWrite(PIN_PUMP[i], LOW);
  }
  analogSetAttenuation(ADC_11db);
  loadSettings();
  writeValve(0);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  server.on("/", []() { server.send(200, "application/json", statusJson()); });
  server.on("/set", handleSet);
  server.on("/pompa", handlePump);
  server.begin();
}

void loop() {
  server.handleClient();
  static uint32_t lastControl = 0;
  const float dt = 1.0;                       // cykl regulacji 1 s
  if (millis() - lastControl < 1000) {
    return;
  }
  lastControl = millis();

  float v33 = 2.0 * readMilliVolts(PIN_V33);  // dzielnik 10k/10k
  float tOut = readNtc(PIN_T_ZEW, R_PULL_ZEW, v33);
  tSupply = readNtc(PIN_T_CO, R_PULL_CO, v33);
  if (!isnan(tOut)) {
    // temperatura zewnetrzna silnie filtrowana (stala ok. 10 min)
    tOutFiltered = isnan(tOutFiltered) ? tOut : tOutFiltered + (tOut - tOutFiltered) * dt / 600.0;
  }
  sensorFault = isnan(tSupply) || isnan(tOutFiltered);
  heatingActive = !sensorFault && tOutFiltered < cfg.summer;

  if (sensorFault) {
    valvePercent = cfg.failsafe;
    integral = 0;
    digitalWrite(PIN_LED, (millis() / 250) % 2);   // szybkie miganie = awaria czujnika
  } else if (tOutFiltered >= cfg.summer) {
    tTarget = NAN;
    valvePercent = 0;
    integral = 0;
    digitalWrite(PIN_LED, LOW);
  } else {
    tTarget = heatingCurve(tOutFiltered);
    float error = tTarget - tSupply;
    float proportional = cfg.kp * error;
    float candidate = integral + cfg.kp * error * dt / cfg.ti;
    float output = proportional + candidate;
    if (output > 0 && output < 100) {
      integral = candidate;                    // anti-windup: calkuj tylko poza nasyceniem
    }
    valvePercent = constrain(proportional + integral, 0, 100);
    digitalWrite(PIN_LED, (millis() / 1000) % 2);  // wolne miganie = regulacja
  }
  writeValve(valvePercent);
  updatePumps();
  Serial.println(statusJson());
}
