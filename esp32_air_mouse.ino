// Glove Mouse v3 - ESP32 DevKit 30 pin + MPU6050
// Core: esp32 by Espressif 3.3.13 | Library: NimBLE-Arduino 2.6.0
#include <Wire.h>
#include <Preferences.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>

// ---------- Pin ----------
const int SDA_PIN = 21, SCL_PIN = 22, LED_PIN = 2;
// Tombol 1..13. Sambungkan tombol antara pin dan GND. Pin yang kosong diabaikan.
const int NB = 13;
const uint8_t PINS[NB] = {25, 26, 27, 32, 33, 13, 14, 4, 16, 17, 18, 19, 23};

// ---------- Pengaturan (tersimpan di flash) ----------
Preferences prefs;
int dpi = 800;
int kbdMode = 0;                 // 0 mouse, 1 keyboard
int invX = 0, invY = 0, swapXY = 0;
String mapM[NB], mapK[NB];

String defM(int i) { return i == 0 ? "LEFT" : i == 1 ? "RIGHT" : i == 2 ? "PAUSE" : "NONE"; }
String defK(int i) { return i == 0 ? "ENTER" : i == 1 ? "ESC" : i == 2 ? "MODE" : "NONE"; }

struct Key { const char *name; uint8_t code; };
const Key KEYS[] = {
  {"ENTER",0x28},{"ESC",0x29},{"BACKSPACE",0x2A},{"TAB",0x2B},{"SPACE",0x2C},
  {"UP",0x52},{"DOWN",0x51},{"LEFTARROW",0x50},{"RIGHTARROW",0x4F},
  {"PAGEUP",0x4B},{"PAGEDOWN",0x4E},{"F5",0x3E},
  {"W",0x1A},{"A",0x04},{"S",0x16},{"D",0x07},{"E",0x08},{"F",0x09},{"R",0x15},{"Q",0x14}
};
uint8_t keyCode(const String &t) {
  for (const Key &k : KEYS) if (t == k.name) return k.code;
  return 0;
}
const char *ACTIONS[] = {"NONE","LEFT","RIGHT","MIDDLE","BACK","FORWARD","SCROLLUP","SCROLLDOWN",
                         "SCROLLHOLD","PAUSE","DPI","MODE","REVX","REVY","CALIB"};
bool validAction(const String &t) {
  for (const char *a : ACTIONS) if (t == a) return true;
  return keyCode(t) != 0;
}

// ---------- BLE HID ----------
const uint8_t REPORT_MAP[] = {
  // Mouse (report ID 1): 5 tombol, X, Y, wheel
  0x05,0x01,0x09,0x02,0xA1,0x01,0x85,0x01,0x09,0x01,0xA1,0x00,
  0x05,0x09,0x19,0x01,0x29,0x05,0x15,0x00,0x25,0x01,0x95,0x05,0x75,0x01,0x81,0x02,
  0x95,0x01,0x75,0x03,0x81,0x03,
  0x05,0x01,0x09,0x30,0x09,0x31,0x09,0x38,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x03,0x81,0x06,
  0xC0,0xC0,
  // Keyboard (report ID 2): modifier, reserved, 6 tombol
  0x05,0x01,0x09,0x06,0xA1,0x01,0x85,0x02,
  0x05,0x07,0x19,0xE0,0x29,0xE7,0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x08,0x81,0x02,
  0x95,0x01,0x75,0x08,0x81,0x01,
  0x95,0x06,0x75,0x08,0x15,0x00,0x25,0x65,0x05,0x07,0x19,0x00,0x29,0x65,0x81,0x00,
  0xC0
};
NimBLEServer *server;
NimBLECharacteristic *inMouse, *inKbd;

bool connected() { return server->getConnectedCount() > 0; }

void sendMouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) {
  if (!connected()) return;
  uint8_t r[4] = {buttons, (uint8_t)x, (uint8_t)y, (uint8_t)wheel};
  inMouse->setValue(r, sizeof(r));
  inMouse->notify();
}
void sendKeys(const uint8_t keys[6]) {
  if (!connected()) return;
  uint8_t r[8] = {0};
  memcpy(r + 2, keys, 6);
  inKbd->setValue(r, sizeof(r));
  inKbd->notify();
}

void startBle() {
  NimBLEDevice::init("Glove Mouse");
  NimBLEDevice::setSecurityAuth(true, false, true);
  server = NimBLEDevice::createServer();
  server->advertiseOnDisconnect(true);
  NimBLEHIDDevice *hid = new NimBLEHIDDevice(server);
  inMouse = hid->getInputReport(1);
  inKbd = hid->getInputReport(2);
  hid->setManufacturer("DIY");
  hid->setPnp(0x02, 0xe502, 0xa111, 0x0210);
  hid->setHidInfo(0x00, 0x01);
  hid->setReportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  hid->setBatteryLevel(100);
  server->start();
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->setAppearance(0x03C2);
  adv->addServiceUUID(hid->getHidService()->getUUID());
  adv->setName("Glove Mouse");
  adv->enableScanResponse(true);
  adv->start();
}

// ---------- MPU6050 ----------
uint8_t mpuAddr = 0x68;
bool mpuOk = false;
float offX = 0, offY = 0, offZ = 0;   // bias gyro
float neutralAx = 0, neutralAy = 0;   // posisi netral untuk mode keyboard

bool mpuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(mpuAddr);
  Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
bool mpuInit() {
  for (uint8_t a : {0x68, 0x69}) {
    mpuAddr = a;
    if (mpuWrite(0x6B, 0x00)) {          // bangunkan sensor
      mpuWrite(0x1A, 0x03);              // low pass filter 44 Hz
      mpuWrite(0x1B, 0x08);              // gyro +-500 deg/s
      mpuWrite(0x1C, 0x00);              // accel +-2g
      delay(50);
      return true;
    }
  }
  return false;
}
// a = percepatan (g), g = kecepatan putar (deg/s)
bool mpuRead(float a[3], float g[3]) {
  Wire.beginTransmission(mpuAddr);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)mpuAddr, 14) != 14) return false;
  int16_t v[7];
  for (int i = 0; i < 7; i++) {
    uint8_t hi = Wire.read(), lo = Wire.read();
    v[i] = (int16_t)((hi << 8) | lo);
  }
  for (int i = 0; i < 3; i++) { a[i] = v[i] / 16384.0f; g[i] = v[i + 4] / 65.5f; }
  return true;
}
// Hanya menerima kalibrasi jika sensor benar-benar diam
bool calibrate() {
  if (!mpuOk) return false;
  float s[5] = {0}, mn[3] = {1e6, 1e6, 1e6}, mx[3] = {-1e6, -1e6, -1e6}, a[3], g[3];
  int n = 0;
  for (int i = 0; i < 200; i++) {
    if (mpuRead(a, g)) {
      for (int j = 0; j < 3; j++) { s[j] += g[j]; mn[j] = min(mn[j], g[j]); mx[j] = max(mx[j], g[j]); }
      s[3] += a[0]; s[4] += a[1]; n++;
    }
    delay(4);
  }
  if (n < 150) { Serial.println("ERR Kalibrasi gagal, cek kabel sensor"); return false; }
  for (int j = 0; j < 3; j++)
    if (mx[j] - mn[j] > 8.0f) { Serial.println("ERR Sensor bergerak, diamkan"); return false; }
  offX = s[0]/n; offY = s[1]/n; offZ = s[2]/n;
  neutralAx = s[3]/n; neutralAy = s[4]/n;
  Serial.println("LOG Kalibrasi selesai");
  return true;
}

// Koreksi pergeseran (drift) saat tangan diam
void trackDrift(const float g[3]) {
  static float s[3], mn[3], mx[3];
  static int n = 0;
  for (int j = 0; j < 3; j++) {
    if (n == 0) { s[j] = 0; mn[j] = mx[j] = g[j]; }
    s[j] += g[j]; mn[j] = min(mn[j], g[j]); mx[j] = max(mx[j], g[j]);
  }
  if (++n < 150) return;                       // 1,5 detik
  if (mx[0]-mn[0] < 1.5f && mx[1]-mn[1] < 1.5f && mx[2]-mn[2] < 1.5f) {
    offX = s[0]/n; offY = s[1]/n; offZ = s[2]/n;
  }
  n = 0;
}

// Sensor yang sempat kehilangan daya akan kembali tidur; deteksi hal itu
bool mpuConfigured() {
  Wire.beginTransmission(mpuAddr);
  Wire.write(0x6B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)mpuAddr, 1) != 1) return false;
  return (Wire.read() & 0x40) == 0;       // bit sleep harus 0
}

// ---------- Simpan / muat ----------
void loadCfg() {
  prefs.begin("glove", false);
  dpi = prefs.getInt("dpi", 800);
  kbdMode = 0;                   // selalu mulai sebagai mouse
  invX = prefs.getInt("invx", 0);
  invY = prefs.getInt("invy", 0);
  swapXY = prefs.getInt("swap", 0);
  for (int i = 0; i < NB; i++) {
    mapM[i] = prefs.getString(("m" + String(i)).c_str(), defM(i));
    mapK[i] = prefs.getString(("k" + String(i)).c_str(), defK(i));
  }
}
void saveInt(const char *k, int v) { prefs.putInt(k, v); }

void printCfg() {
  Serial.printf("CFG {\"dpi\":%d,\"mode\":%d,\"invx\":%d,\"invy\":%d,\"swap\":%d,\"sensor\":%d,\"ble\":%d,\"m\":[",
                dpi, kbdMode, invX, invY, swapXY, mpuOk, connected());
  for (int i = 0; i < NB; i++) Serial.printf("%s\"%s\"", i ? "," : "", mapM[i].c_str());
  Serial.print("],\"k\":[");
  for (int i = 0; i < NB; i++) Serial.printf("%s\"%s\"", i ? "," : "", mapK[i].c_str());
  Serial.println("]}");
}

void releaseAll();

// ---------- Perintah dari aplikasi (USB serial) ----------
bool live = false;
void handleCommand(String line) {
  line.trim();
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  if (cmd == "GET") { printCfg(); return; }
  if (cmd == "CALIB") { calibrate(); return; }
  if (cmd == "LIVE") { live = arg.toInt(); return; }
  if (cmd == "DPI") { dpi = constrain(arg.toInt(), 200, 3200); saveInt("dpi", dpi); }
  else if (cmd == "MODE") { kbdMode = arg.toInt() ? 1 : 0; releaseAll(); }
  else if (cmd == "INVX") { invX = arg.toInt() ? 1 : 0; saveInt("invx", invX); }
  else if (cmd == "INVY") { invY = arg.toInt() ? 1 : 0; saveInt("invy", invY); }
  else if (cmd == "SWAP") { swapXY = arg.toInt() ? 1 : 0; saveInt("swap", swapXY); }
  else if (cmd == "RESET") { prefs.clear(); prefs.end(); loadCfg(); }
  else if (cmd == "BTN") {            // BTN <1..13> <M|K> <AKSI>
    int n; char which; char act[16];
    if (sscanf(arg.c_str(), "%d %c %15s", &n, &which, act) != 3 || n < 1 || n > NB ||
        (which != 'M' && which != 'K') || !validAction(act)) {
      Serial.println("ERR Perintah tombol tidak valid"); return;
    }
    int i = n - 1;
    if (which == 'M') { mapM[i] = act; prefs.putString(("m" + String(i)).c_str(), act); }
    else              { mapK[i] = act; prefs.putString(("k" + String(i)).c_str(), act); }
  }
  else { Serial.println("ERR Perintah tidak dikenal"); return; }
  Serial.println("LOG Pengaturan disimpan: " + line);
  printCfg();
}

// ---------- Tombol ----------
bool stable[NB], lastRaw[NB];
uint32_t changedAt[NB];
String held[NB];                      // aksi yang sedang ditahan

void releaseAll() {
  uint8_t none[6] = {0};
  sendMouse(0, 0, 0, 0);
  sendKeys(none);
}

void onPress(int i) {
  String a = kbdMode ? mapK[i] : mapM[i];
  held[i] = a;
  Serial.printf("LOG Tombol %d ditekan: %s\n", i + 1, a.c_str());
  if (a == "DPI") {
    dpi = dpi < 800 ? 800 : dpi < 1200 ? 1200 : dpi < 1600 ? 1600 : dpi < 2400 ? 2400 : 400;
    saveInt("dpi", dpi); printCfg();
  } else if (a == "MODE") {
    releaseAll();
    kbdMode = !kbdMode; printCfg();
  } else if (a == "REVX") { invX = !invX; saveInt("invx", invX); printCfg(); }
  else if (a == "REVY") { invY = !invY; saveInt("invy", invY); printCfg(); }
  else if (a == "CALIB") calibrate();
  else if (a == "SCROLLUP") sendMouse(0, 0, 0, 1);
  else if (a == "SCROLLDOWN") sendMouse(0, 0, 0, -1);
}

void readButtons() {
  for (int i = 0; i < NB; i++) {
    bool raw = digitalRead(PINS[i]) == LOW;
    if (raw != lastRaw[i]) { lastRaw[i] = raw; changedAt[i] = millis(); }
    if (raw != stable[i] && millis() - changedAt[i] > 20) {   // debounce
      stable[i] = raw;
      if (raw) onPress(i); else held[i] = "";
    }
  }
}
bool isHeld(const char *a) {
  for (int i = 0; i < NB; i++) if (held[i] == a) return true;
  return false;
}

bool buttonDown() {
  for (int i = 0; i < NB; i++) if (held[i].length()) return true;
  return false;
}

// ---------- Program utama ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(LED_PIN, OUTPUT);
  for (int i = 0; i < NB; i++) pinMode(PINS[i], INPUT_PULLUP);
  loadCfg();
  Wire.begin(SDA_PIN, SCL_PIN, 100000);   // lebih tahan kabel jumper
  Wire.setTimeOut(20);
  mpuOk = mpuInit();
  Serial.println(mpuOk ? "LOG Sensor MPU6050 terdeteksi" : "ERR Sensor MPU6050 tidak terdeteksi, cek kabel");
  calibrate();
  startBle();
  Serial.println("LOG Bluetooth aktif dengan nama Glove Mouse");
}

String rx;
float remX = 0, remY = 0, scrollAcc = 0;
uint8_t lastButtons = 0, lastKeys[6] = {0};
bool wasConnected = false;
uint32_t lastTick = 0, lastRetry = 0, lastLive = 0, lastCheck = 0;
float smoothX = 0, smoothY = 0;
uint32_t lastReport = 0, lastMotion = 0;
int errorCount = 0;
bool idle = false;
int failCount = 0;

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { handleCommand(rx); rx = ""; }
    else if (rx.length() < 64) rx += c;
  }
  if (millis() - lastTick < 10) return;       // 100 kali per detik
  lastTick = millis();

  if (connected() != wasConnected) {
    wasConnected = connected();
    Serial.println(wasConnected ? "LOG Bluetooth terhubung" : "LOG Bluetooth terputus");
    lastButtons = 0; memset(lastKeys, 0, 6);
  }
  digitalWrite(LED_PIN, wasConnected ? HIGH : (millis() / 500) % 2);
  readButtons();

  float a[3] = {0}, g[3] = {0};
  bool valid = mpuRead(a, g) && !(a[0] == 0 && a[1] == 0 && a[2] == 0);
  if (valid && millis() - lastCheck > 500) {
    lastCheck = millis();
    if (!mpuConfigured()) valid = false;
  }
  if (valid) failCount = 0; else failCount++;
  // Pemulihan cepat: ulangi koneksi I2C tanpa kalibrasi ulang
  if (failCount >= 3 && millis() - lastRetry > 200) {
    lastRetry = millis();
    Wire.end();
    Wire.begin(SDA_PIN, SCL_PIN, 100000);
    Wire.setTimeOut(20);
    mpuOk = mpuInit();
    errorCount++;
  }
  if (errorCount && millis() - lastReport > 3000) {
    lastReport = millis();
    Serial.printf("ERR Sensor terputus %d kali, cek kabel VCC GND SDA SCL\n", errorCount);
    errorCount = 0;
  }
  if (valid) trackDrift(g);

  // Siaga: diam 10 detik = kursor dimatikan, bangun seketika saat digerakkan
  if (valid) {
    float speed = fabsf(g[0] - offX) + fabsf(g[1] - offY) + fabsf(g[2] - offZ);
    if (speed > 8.0f || buttonDown()) {
      lastMotion = millis();
      if (idle) { idle = false; Serial.println("LOG Aktif"); }
    } else if (!idle && millis() - lastMotion > 10000) {
      idle = true; Serial.println("LOG Siaga");
    }
  }

  if (live && millis() - lastLive > 200) {
    lastLive = millis();
    Serial.printf("IMU %.1f %.1f %.1f\n", g[0] - offX, g[1] - offY, g[2] - offZ);
  }

  // Tombol mouse
  uint8_t buttons = 0;
  if (!kbdMode) {
    if (isHeld("LEFT")) buttons |= 1;
    if (isHeld("RIGHT")) buttons |= 2;
    if (isHeld("MIDDLE")) buttons |= 4;
    if (isHeld("BACK")) buttons |= 8;
    if (isHeld("FORWARD")) buttons |= 16;
  }

  // Tombol keyboard (dan arah dari kemiringan tangan)
  uint8_t keys[6] = {0};
  int n = 0;
  auto addKey = [&](uint8_t c) { if (c && n < 6) keys[n++] = c; };
  for (int i = 0; i < NB; i++) if (held[i].length()) addKey(keyCode(held[i]));

  int dx = 0, dy = 0, wheel = 0;
  if (valid && !idle && !isHeld("PAUSE")) {
    // Sumbu bawaan: putar kiri-kanan = gyro Z, angguk atas-bawah = gyro Y
    float mx = -(g[2] - offZ), my = (g[1] - offY);
    if (swapXY) { float t = mx; mx = my; my = t; }
    if (invX) mx = -mx;
    if (invY) my = -my;
    // zona mati 2 deg/s tanpa lompatan, lalu dihaluskan
    mx = fabsf(mx) < 2.0f ? 0 : mx - copysignf(2.0f, mx);
    my = fabsf(my) < 2.0f ? 0 : my - copysignf(2.0f, my);
    smoothX += 0.6f * (mx - smoothX);
    smoothY += 0.6f * (my - smoothY);
    mx = fabsf(smoothX) < 0.5f ? 0 : smoothX;
    my = fabsf(smoothY) < 0.5f ? 0 : smoothY;

    if (kbdMode) {
      float tx = a[1] - neutralAy, ty = a[0] - neutralAx;
      if (swapXY) { float t = tx; tx = ty; ty = t; }
      if (invX) tx = -tx;
      if (invY) ty = -ty;
      if (tx > 0.35f) addKey(0x4F); else if (tx < -0.35f) addKey(0x50);
      if (ty > 0.35f) addKey(0x51); else if (ty < -0.35f) addKey(0x52);
    } else if (isHeld("SCROLLHOLD")) {
      scrollAcc += -my * 0.002f;
      wheel = (int)scrollAcc; scrollAcc -= wheel;
    } else {
      float k = dpi / 800.0f * 0.15f;
      remX += mx * k; remY += my * k;
      dx = constrain((int)remX, -80, 80); remX -= (int)remX;
      dy = constrain((int)remY, -80, 80); remY -= (int)remY;
    }
  }

  if (!kbdMode && (dx || dy || wheel || buttons != lastButtons)) {
    sendMouse(buttons, dx, dy, wheel);
    lastButtons = buttons;
  }
  if (memcmp(keys, lastKeys, 6) != 0) {
    sendKeys(keys);
    memcpy(lastKeys, keys, 6);
  }
}