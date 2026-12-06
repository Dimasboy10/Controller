// ESP32 BLE Car - Nordic UART Service, driver motor L298N
// Perintah: F=maju B=mundur L=kiri R=kanan S=stop +=speed naik -=speed turun W=lampu H=klakson
// Butuh ESP32 Arduino core 3.x (ledcAttach). Untuk core 2.x lihat catatan di bawah.
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define SVC_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define RX_UUID  "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define TX_UUID  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

// Sesuaikan pin dengan rangkaianmu
#define IN1 26
#define IN2 27
#define IN3 14
#define IN4 12
#define ENA 25
#define ENB 33
#define LIGHT 2
#define HORN  4

int speedVal = 180;       // 0-255
bool lightOn = false;
BLECharacteristic *txChar;
bool connected = false;

void notify(String s) {
  if (!connected) return;
  s += "\n";
  txChar->setValue((uint8_t*)s.c_str(), s.length());
  txChar->notify();
}

void drive(int a, int b, int c, int d) {
  digitalWrite(IN1, a); digitalWrite(IN2, b);
  digitalWrite(IN3, c); digitalWrite(IN4, d);
  ledcWrite(ENA, speedVal); ledcWrite(ENB, speedVal);
}

void handle(char c) {
  switch (c) {
    case 'F': drive(HIGH, LOW, HIGH, LOW); notify("OK FORWARD"); break;
    case 'B': drive(LOW, HIGH, LOW, HIGH); notify("OK BACK"); break;
    case 'L': drive(LOW, HIGH, HIGH, LOW); notify("OK LEFT"); break;
    case 'R': drive(HIGH, LOW, LOW, HIGH); notify("OK RIGHT"); break;
    case 'S': drive(LOW, LOW, LOW, LOW); notify("OK STOP"); break;
    case '+': speedVal = min(255, speedVal + 25); ledcWrite(ENA, speedVal); ledcWrite(ENB, speedVal); notify("SPEED: " + String(speedVal)); break;
    case '-': speedVal = max(60, speedVal - 25);  ledcWrite(ENA, speedVal); ledcWrite(ENB, speedVal); notify("SPEED: " + String(speedVal)); break;
    case 'W': lightOn = !lightOn; digitalWrite(LIGHT, lightOn); notify(lightOn ? "LIGHT ON" : "LIGHT OFF"); break;
    case 'H': digitalWrite(HORN, HIGH); delay(150); digitalWrite(HORN, LOW); notify("HORN"); break;
  }
}

class SrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer*) { connected = true; }
  void onDisconnect(BLEServer* s) {
    connected = false;
    drive(LOW, LOW, LOW, LOW);          // aman: berhenti saat putus
    s->getAdvertising()->start();
  }
};

class RxCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* ch) {
    String v = ch->getValue();
    for (size_t i = 0; i < v.length(); i++) {
      char c = toupper(v[i]);
      if (c != '\n' && c != '\r') handle(c);
    }
  }
};

void setup() {
  Serial.begin(115200);
  int pins[] = {IN1, IN2, IN3, IN4, LIGHT, HORN};
  for (int p : pins) pinMode(p, OUTPUT);
  ledcAttach(ENA, 1000, 8);   // core 2.x: ledcSetup(0,1000,8); ledcAttachPin(ENA,0); dan ledcWrite(0/1, ...)
  ledcAttach(ENB, 1000, 8);
  drive(LOW, LOW, LOW, LOW);

  BLEDevice::init("ESP32-CAR");
  BLEServer* srv = BLEDevice::createServer();
  srv->setCallbacks(new SrvCb());
  BLEService* svc = srv->createService(SVC_UUID);

  txChar = svc->createCharacteristic(TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  txChar->addDescriptor(new BLE2902());

  BLECharacteristic* rx = svc->createCharacteristic(
      RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new RxCb());

  svc->start();
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->start();
  Serial.println("ESP32-CAR siap");
}

void loop() { delay(10); }
