// =====================================================
// ECG (AD8232) + MPU6050 + OLED + LoRaWAN OTAA (EU868)
// Carte : LILYGO T3-S3 (ESP32-S3 + SX1262)
// Arduino IDE : Board = ESP32S3 Dev Module, USB CDC On Boot = Enabled
// Bibliotheques : Adafruit GFX, Adafruit SSD1306, RadioLib 7.7.x
//   (RadioLib 8.x a une API differente : choisir la version 7.x)
// Trame : voir docs/payload-and-status.md (8 octets, FPort 1)
// Avant de televerser : renseigner devEUI et appKey ci-dessous.
// =====================================================
#include <Wire.h>
#include <SPI.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <RadioLib.h>

// =====================================================
// CHIRPSTACK - LoRaWAN 1.0.4 / EU868
// JoinEUI doit etre IDENTIQUE a celui du device dans ChirpStack.
// =====================================================
uint64_t joinEUI = 0x0000000000000000ULL;
uint64_t devEUI  = 0x0000000000000000ULL;   // <- A REMPLIR : Device EUI du device ChirpStack

// A REMPLIR : "Application key" du device ChirpStack (onglet OTAA keys), 16 octets.
// Ne publie JAMAIS une vraie cle sur GitHub.
uint8_t appKey[16] = {
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00
};

#define LORA_PORT       1
#define TX_PERIOD_MS    15000UL
#define TX_ALERT_MIN_MS 5000UL
#define JOIN_RETRY_MS   30000UL

// LILYGO T3-S3 SX1262
#define LORA_SCK  5
#define LORA_MISO 3
#define LORA_MOSI 6
#define LORA_CS   7
#define LORA_RST  8
#define LORA_DIO1 33
#define LORA_BUSY 34

SX1262 radio = new Module(LORA_CS, LORA_DIO1, LORA_RST, LORA_BUSY);
LoRaWANNode node(&radio, &EU868);
Preferences prefs;

bool radioReady = false;
bool loraOk = false;
uint32_t lastTxMs = 0;
uint32_t lastTxOkMs = 0;
uint32_t lastJoinTryMs = 0;
uint32_t pktCount = 0;
bool lastMovingSent = false;

// OLED
#define OLED_SDA 18
#define OLED_SCL 17
Adafruit_SSD1306 display(128, 64, &Wire, -1);

// MPU6050
#define SDA_PIN 40
#define SCL_PIN 41
const int MPU_addr = 0x68;
int16_t AcX = 0, AcY = 0, AcZ = 0;
int16_t pX = 0, pY = 0, pZ = 0;
bool mpuOk = false;
bool havePrev = false;
uint8_t mpuFails = 0;
#define MOVE_THRESHOLD 2500
#define MOVE_HOLD_MS 600
uint32_t lastMoveMs = 0;

// ECG AD8232
#define ECG_PIN 1
#define ECG_FS_HZ 250
#define DECIM 4
#define PT_RATE (ECG_FS_HZ / (float)DECIM)

// ECG display
#define FRAME_Y 13
#define FRAME_H 35
#define GRAPH_Y 16
#define GRAPH_H 29
#define GRAPH_W 128
#define MIN_SPAN 300
#define SWEEP_GAP 6
int rbuf[GRAPH_W];
int curX = 0;
int vminG = 0;
int vmaxG = 4095;

// ECG ring buffer (512 = environ 8 s a 62.5 Hz, doit rester une puissance de 2)
#define RING 512
volatile int ring[RING];
volatile uint16_t ringHead = 0;   // ecrit uniquement par ecgTask (core 0)
uint16_t ringTail = 0;            // ecrit uniquement par loop() (core 1)

// BPM
uint32_t sampleIdx = 0;
uint32_t lastBeatIdx = 0;
bool haveBeat = false;
int prevV = 0;
float bpm = 0;
uint32_t lastBeatMs = 0;

// Timing
const uint32_t MPU_PERIOD_MS = 50;
const uint32_t OLED_PERIOD_MS = 80;
uint32_t lastMpuMs = 0;
uint32_t lastOledMs = 0;
uint32_t lastRecoverMs = 0;

// =====================================================
// ECG acquisition task - Core 0
// =====================================================
void ecgTask(void *p) {
  TickType_t last = xTaskGetTickCount();
  const TickType_t period = pdMS_TO_TICKS(1000 / ECG_FS_HZ);
  long sum = 0;
  int n = 0;

  for (;;) {
    sum += analogRead(ECG_PIN);
    n++;
    if (n >= DECIM) {
      uint16_t head = ringHead;
      ring[head % RING] = (int)(sum / n);
      ringHead = head + 1;   // le depassement est gere cote consommateur
      sum = 0;
      n = 0;
    }
    vTaskDelayUntil(&last, period);
  }
}

// =====================================================
// MPU6050
// =====================================================
bool mpuInit() {
  Wire1.beginTransmission(MPU_addr);
  Wire1.write(0x6B);
  Wire1.write(0);
  return Wire1.endTransmission(true) == 0;
}

bool mpuRead() {
  Wire1.beginTransmission(MPU_addr);
  Wire1.write(0x3B);
  if (Wire1.endTransmission(false) != 0) return false;
  if (Wire1.requestFrom(MPU_addr, 6, true) != 6) return false;

  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire1.read();

  AcX = (int16_t)((b[0] << 8) | b[1]);
  AcY = (int16_t)((b[2] << 8) | b[3]);
  AcZ = (int16_t)((b[4] << 8) | b[5]);
  return true;
}

void mpuRecover() {
  Wire1.end();
  pinMode(SDA_PIN, INPUT_PULLUP);
  pinMode(SCL_PIN, OUTPUT);
  for (int i = 0; i < 9; i++) {
    digitalWrite(SCL_PIN, HIGH);
    delayMicroseconds(5);
    digitalWrite(SCL_PIN, LOW);
    delayMicroseconds(5);
  }
  pinMode(SCL_PIN, INPUT_PULLUP);
  Wire1.begin(SDA_PIN, SCL_PIN);
  Wire1.setClock(100000);
  Wire1.setTimeOut(20);
  mpuOk = mpuInit();
  havePrev = false;
}

// =====================================================
// LoRaWAN OTAA
// =====================================================
bool loraInit() {
  Serial.println("\n=== INITIALISATION LoRaWAN ===");

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);
  radio.setDio2AsRfSwitch(true);

  int16_t st = radio.begin(868.0);
  Serial.printf("radio.begin: %d\n", st);
  if (st != RADIOLIB_ERR_NONE) {
    Serial.println("ERREUR : SX1262 non initialise");
    return false;
  }
  Serial.println("SX1262 OK");

  // LoRaWAN 1.0.x : l'AppKey sert de nwkKey ET d'appKey dans RadioLib.
  // (avec NULL, le MIC du JoinRequest est faux -> join impossible)
  st = node.beginOTAA(joinEUI, devEUI, appKey, appKey);
  Serial.printf("beginOTAA: %d\n", st);
  if (st != RADIOLIB_ERR_NONE) {
    Serial.println("ERREUR : configuration OTAA");
    return false;
  }

  node.setADR(false);
  st = node.setDatarate(5); // EU868 DR5 = SF7 / BW125
  Serial.printf("setDatarate: %d\n", st);
  // pas de return ici : un echec de datarate ne doit pas bloquer le join

  prefs.begin("lorawan", false);
  uint8_t nb[RADIOLIB_LORAWAN_NONCES_BUF_SIZE];
  size_t saved = prefs.getBytes("nonces", nb, sizeof(nb));
  if (saved == sizeof(nb)) {
    st = node.setBufferNonces(nb);
    Serial.printf("setBufferNonces: %d\n", st);
    if (st != RADIOLIB_ERR_NONE) {
      Serial.println("Nonces sauvegardes invalides; nouveau OTAA.");
    } else {
      Serial.println("Nonces restaurees");
    }
  } else {
    Serial.println("Aucun nonce sauvegarde; premier Join.");
  }

  Serial.println("LoRaWAN initialise");
  return true;
}

void loraTryJoin(uint32_t now) {
  if (!radioReady) return;
  if (lastJoinTryMs != 0 && now - lastJoinTryMs < JOIN_RETRY_MS) return;
  lastJoinTryMs = now;

  Serial.println("\n=== JOIN OTAA EN COURS ===");
  int16_t st = node.activateOTAA();
  Serial.printf("activateOTAA: %d  (-1118 = nouvelle session, -1117 = session restauree)\n", st);

  // Sauvegarde du bloc de nonces apres chaque tentative.
  uint8_t nb[RADIOLIB_LORAWAN_NONCES_BUF_SIZE];
  memcpy(nb, node.getBufferNonces(), sizeof(nb));
  prefs.putBytes("nonces", nb, sizeof(nb));

  if (st == RADIOLIB_LORAWAN_NEW_SESSION ||
      st == RADIOLIB_LORAWAN_SESSION_RESTORED ||
      node.isActivated()) {
    loraOk = node.isActivated();
    if (loraOk) {
      Serial.println("========================");
      Serial.println("JOIN / SESSION LoRaWAN OK");
      Serial.printf("DevAddr: %08lX\n", (unsigned long)node.getDevAddr());
      Serial.println("========================");
      return;
    }
  }

  loraOk = false;
  Serial.println("JOIN OTAA ECHEC - nouvelle tentative dans 30 s");
}

// =====================================================
// Uplink: 8 octets sur FPort 1
// BPM, X/Y/Z en mg (int16 big-endian), mouvement
// =====================================================
void loraService(uint32_t now, bool moving) {
  if (!radioReady) return;

  if (!node.isActivated()) {
    loraOk = false;
    loraTryJoin(now);
    return;
  }
  loraOk = true;

  bool alert = moving && !lastMovingSent &&
               (now - lastTxMs >= TX_ALERT_MIN_MS);
  bool period = (now - lastTxMs >= TX_PERIOD_MS);

  if (!alert && !period) {
    if (!moving) lastMovingSent = false;
    return;
  }

  int16_t gx = (int16_t)((long)AcX * 1000 / 16384);
  int16_t gy = (int16_t)((long)AcY * 1000 / 16384);
  int16_t gz = (int16_t)((long)AcZ * 1000 / 16384);
  uint8_t b = (uint8_t)constrain((int)(bpm + 0.5f), 0, 255);

  uint8_t pl[8];
  pl[0] = b;
  pl[1] = (uint8_t)(gx >> 8); pl[2] = (uint8_t)(gx & 0xFF);
  pl[3] = (uint8_t)(gy >> 8); pl[4] = (uint8_t)(gy & 0xFF);
  pl[5] = (uint8_t)(gz >> 8); pl[6] = (uint8_t)(gz & 0xFF);
  pl[7] = moving ? 1 : 0;

  Serial.println("Envoi LoRaWAN...");
  // RadioLib 7.7.0 : >0 = downlink recu (fenetre), 0 = pas de downlink, <0 = erreur
  int16_t st = node.sendReceive(pl, sizeof(pl), LORA_PORT);

  if (st >= RADIOLIB_ERR_NONE) {
    lastTxMs = millis();
    lastTxOkMs = lastTxMs;
    pktCount++;
    lastMovingSent = moving;
    Serial.printf("UP #%lu BPM=%u X=%d Y=%d Z=%d M=%d\n",
                  (unsigned long)pktCount, b, gx, gy, gz, moving);
    if (st > 0) Serial.println("Downlink recu");
  } else {
    lastTxMs = millis();
    Serial.printf("Erreur uplink: %d\n", st);
    if (!node.isActivated()) loraOk = false;
  }
}

// =====================================================
// OLED helpers
// =====================================================
void drawHeart(int x, int y, bool big) {
  if (big) {
    display.fillCircle(x + 3, y + 3, 3, SSD1306_WHITE);
    display.fillCircle(x + 8, y + 3, 3, SSD1306_WHITE);
    display.fillTriangle(x, y + 5, x + 11, y + 5, x + 5, y + 11, SSD1306_WHITE);
  } else {
    display.fillCircle(x + 3, y + 3, 2, SSD1306_WHITE);
    display.fillCircle(x + 7, y + 3, 2, SSD1306_WHITE);
    display.fillTriangle(x + 1, y + 4, x + 9, y + 4, x + 5, y + 9, SSD1306_WHITE);
  }
}

void drawAxis(int x0, char label, int mg) {
  display.drawRect(x0, 49, 40, 5, SSD1306_WHITE);
  int cx = x0 + 20;
  int w = constrain(mg, -1000, 1000) * 18 / 1000;
  if (w >= 0) display.fillRect(cx, 50, w, 3, SSD1306_WHITE);
  else display.fillRect(cx + w, 50, -w, 3, SSD1306_WHITE);
  display.drawFastVLine(cx, 48, 7, SSD1306_WHITE);
  display.setCursor(x0, 56);
  display.printf("%c%d", label, mg);
}

void drawLoraStatus(uint32_t now) {
  if (!loraOk) {
    display.setCursor(64, 2);
    display.print("LR?");
    return;
  }
  bool recent = lastTxOkMs != 0 && (now - lastTxOkMs) < 350;
  display.drawFastVLine(66, 4, 6, SSD1306_WHITE);
  display.drawPixel(65, 3, SSD1306_WHITE);
  display.drawPixel(67, 3, SSD1306_WHITE);
  if (recent) {
    display.drawLine(63, 1, 63, 5, SSD1306_WHITE);
    display.drawLine(69, 1, 69, 5, SSD1306_WHITE);
    display.drawLine(61, 0, 61, 6, SSD1306_WHITE);
    display.drawLine(71, 0, 71, 6, SSD1306_WHITE);
  }
}

void splash() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(16, 6);
  display.print("ECG+MPU");
  display.setTextSize(1);
  display.setCursor(34, 30);
  display.print("Health Monitor");
  drawHeart(58, 46, true);
  display.display();
  delay(1200);
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  // Attendre l'USB CDC (max 5 s) pour ne pas perdre les premiers messages
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 5000) delay(10);
  delay(500);

  Serial.println("\n================================");
  Serial.println(" ECG + MPU6050 + LoRaWAN OTAA");
  Serial.println(" LILYGO T3-S3 / SX1262 / EU868");
  Serial.println("================================");

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED non detectee");
  } else {
    display.setTextColor(SSD1306_WHITE);
    splash();
    display.setTextSize(1);
  }

  Wire1.begin(SDA_PIN, SCL_PIN);
  Wire1.setClock(100000);
  Wire1.setTimeOut(20);
  mpuOk = mpuInit();
  Serial.println(mpuOk ? "MPU6050 OK" : "Erreur MPU6050!");

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  for (int i = 0; i < GRAPH_W; i++) rbuf[i] = 2048;

  radioReady = loraInit();
  Serial.println(radioReady ? "LoRaWAN pret" : "Erreur initialisation LoRaWAN");

  xTaskCreatePinnedToCore(ecgTask, "ecg", 3072, NULL, 2, NULL, 0);
  Serial.println("Systeme pret");
}

// =====================================================
// LOOP
// =====================================================
void loop() {
  uint32_t now = millis();

  // MPU6050 - 20 Hz
  if (now - lastMpuMs >= MPU_PERIOD_MS) {
    lastMpuMs = now;
    if (mpuRead()) {
      mpuOk = true;
      mpuFails = 0;
      if (havePrev) {
        int d = abs(AcX - pX) + abs(AcY - pY) + abs(AcZ - pZ);
        if (d > MOVE_THRESHOLD) lastMoveMs = now;
      }
      pX = AcX; pY = AcY; pZ = AcZ;
      havePrev = true;
    } else {
      mpuOk = false;
      mpuFails++;
      if (mpuFails >= 3 && now - lastRecoverMs >= 1000) {
        lastRecoverMs = now;
        mpuFails = 0;
        mpuRecover();
      }
    }
  }

  bool moving = lastMoveMs != 0 && (now - lastMoveMs) < MOVE_HOLD_MS;
  loraService(now, moving);

  // OLED / ECG display
  if (now - lastOledMs >= OLED_PERIOD_MS) {
    lastOledMs = now;
    int thr = vminG + (int)((vmaxG - vminG) * 0.65f);
    uint32_t minGap = (uint32_t)(PT_RATE * 0.30f);

    // Snapshot de l'index producteur + gestion du depassement cote consommateur
    uint16_t headSnapshot = ringHead;
    if ((uint16_t)(headSnapshot - ringTail) > RING - 1) {
      ringTail = headSnapshot - (RING - 1);
    }
    while (ringTail != headSnapshot) {
      int v = ring[ringTail % RING];
      ringTail++;
      rbuf[curX] = v;
      curX = (curX + 1) % GRAPH_W;
      sampleIdx++;

      if (v > thr && prevV <= thr && (vmaxG - vminG) >= MIN_SPAN &&
          (!haveBeat || sampleIdx - lastBeatIdx > minGap)) {
        if (haveBeat) {
          float nb = 60.0f * PT_RATE / (float)(sampleIdx - lastBeatIdx);
          if (nb >= 40 && nb <= 200) bpm = (bpm == 0) ? nb : bpm * 0.7f + nb * 0.3f;
        }
        haveBeat = true;
        lastBeatIdx = sampleIdx;
        lastBeatMs = now;
      }
      prevV = v;
    }

    if (haveBeat && now - lastBeatMs > 3000) {
      bpm = 0;
      haveBeat = false;
    }

    int vmin = 4095, vmax = 0;
    for (int i = 0; i < GRAPH_W; i++) {
      if (rbuf[i] < vmin) vmin = rbuf[i];
      if (rbuf[i] > vmax) vmax = rbuf[i];
    }
    vminG = vmin;
    vmaxG = vmax;
    int mid = (vmin + vmax) / 2;
    int span = max(vmax - vmin, MIN_SPAN);
    int base = mid - span / 2;
    bool beatFlash = (now - lastBeatMs) < 140 && lastBeatMs != 0;
    int gx = (int)((long)AcX * 1000 / 16384);
    int gy = (int)((long)AcY * 1000 / 16384);
    int gz = (int)((long)AcZ * 1000 / 16384);

    display.clearDisplay();
    drawHeart(0, 0, beatFlash);
    display.setCursor(17, 2);
    if (bpm > 0) display.printf("%d", (int)(bpm + 0.5f));
    else display.print("--");
    display.setCursor(41, 2);
    display.print("BPM");
    drawLoraStatus(now);

    if (!mpuOk) {
      display.drawRoundRect(88, 0, 40, 11, 3, SSD1306_WHITE);
      display.setCursor(98, 2);
      display.print("MPU?");
    } else if (moving) {
      display.fillRoundRect(88, 0, 40, 11, 3, SSD1306_WHITE);
      display.setTextColor(SSD1306_BLACK);
      display.setCursor(94, 2);
      display.print("MOVE!");
      display.setTextColor(SSD1306_WHITE);
    } else {
      display.drawRoundRect(88, 0, 40, 11, 3, SSD1306_WHITE);
      display.setCursor(94, 2);
      display.print("STILL");
    }

    display.drawRoundRect(0, FRAME_Y, 128, FRAME_H, 3, SSD1306_WHITE);
    int gyMid = GRAPH_Y + GRAPH_H / 2;
    for (int x = 4; x < 124; x += 6) display.drawPixel(x, gyMid, SSD1306_WHITE);
    for (int x = 21; x < 124; x += 21) {
      for (int y = GRAPH_Y; y < GRAPH_Y + GRAPH_H; y += 6)
        display.drawPixel(x, y, SSD1306_WHITE);
    }

    int py = 0;
    for (int i = 0; i < GRAPH_W; i++) {
      int v = rbuf[i];
      int y = GRAPH_Y + GRAPH_H - 1 -
              (int)((long)(v - base) * (GRAPH_H - 1) / span);
      y = constrain(y, GRAPH_Y, GRAPH_Y + GRAPH_H - 1);
      int d = (i - curX + GRAPH_W) % GRAPH_W;
      if (i > 0 && d >= SWEEP_GAP) {
        display.drawLine(i - 1, py, i, y, SSD1306_WHITE);
        if (y < GRAPH_Y + GRAPH_H - 1) display.drawPixel(i, y + 1, SSD1306_WHITE);
      }
      py = y;
    }

    drawAxis(0, 'X', gx);
    drawAxis(44, 'Y', gy);
    drawAxis(88, 'Z', gz);
    display.display();
  }
}