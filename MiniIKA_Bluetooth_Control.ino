// Bluetooth bağlantısı için gerekli kütüphaneler eklenir.
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// Motorların bağlantı pinleri tanımlanır.
const int S1_IN1 = MOSI, S1_IN2 = D8;
const int S2_IN1 = D1,   S2_IN2 = D0;
const int PWM_EN = D9;

// Bluetooth servis ve veri kanallarının kimlikleri belirlenir.
#define SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define RX_UUID      "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define TX_UUID      "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

// Başlangıç motor hızı, hareket komutu ve aktif tuş bilgisi tutulur.
int hiz = 150;
volatile char komut = 'S';
volatile int aktifTus = 0;

// Motorun yönünü ve hızını kontrol eden fonksiyondur.
void surucu(int in1, int in2, int h) {
  h = constrain(h, -255, 255);s
  if (h > 0)      { analogWrite(in1, h); analogWrite(in2, 0); }
  else if (h < 0) { analogWrite(in1, 0); analogWrite(in2, -h); }
  else            { analogWrite(in1, 0); analogWrite(in2, 0); }
}

// İki motorun birlikte kontrol edilmesini sağlar.
void surus(int s1, int s2) {
  surucu(S1_IN1, S1_IN2, s1);
  surucu(S2_IN1, S2_IN2, s2);
}

// Bluetooth üzerinden telefondan gelen komutları karşılar.
class RxCallback : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) {
    auto v = c->getValue();
    if (v.length() == 0) return;

    // Uygulamadan gelen tuş ve hız komutları değerlendirilir.
    if (v.length() >= 4 && v[0] == '!' && v[1] == 'B') {
      int tus = v[2] - '0';
      bool basili = (v[3] == '1');
      if (basili) {
        if (tus == 1) hiz = 100;
        else if (tus == 2) hiz = 150;
        else if (tus == 3) hiz = 200;
        else if (tus == 4) hiz = 255;
        else if (tus == 5) { komut = 'F'; aktifTus = tus; }
        else if (tus == 6) { komut = 'B'; aktifTus = tus; }
        else if (tus == 7) { komut = 'L'; aktifTus = tus; }
        else if (tus == 8) { komut = 'R'; aktifTus = tus; }
      } else if (tus == aktifTus) {
        // Hareket tuşu bırakıldığında araç durdurulur.
        komut = 'S';
        aktifTus = 0;
      }
      return;
    }

    // Terminal üzerinden de harf ve sayı ile komut gönderilebilir.
    char k = v[0];
    if (k >= '1' && k <= '9') hiz = (k - '0') * 28;
    else komut = toupper(k);
  }
};

// Bluetooth bağlantısının kurulma ve kesilme durumlarını yönetir.
class SrvCallback : public BLEServerCallbacks {
  void onConnect(BLEServer *s) {}
  void onDisconnect(BLEServer *s) {
    // Bağlantı kesilirse araç durdurulur ve Bluetooth yeniden yayın yapar.
    komut = 'S';
    aktifTus = 0;
    BLEDevice::startAdvertising();
  }
};

// Başlangıç ayarlarının yapıldığı bölümdür.
void setup() {
  pinMode(PWM_EN, OUTPUT);
  digitalWrite(PWM_EN, HIGH);
  surus(0, 0);

  // Bluetooth cihazı başlatılır ve adı belirlenir.
  BLEDevice::init("MiniIKA_siyah");
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new SrvCallback());
  BLEService *svc = server->createService(SERVICE_UUID);

  // Telefondan veri alma ve bildirim gönderme kanalları oluşturulur.
  BLECharacteristic *tx = svc->createCharacteristic(
      TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  tx->addDescriptor(new BLE2902());

  BLECharacteristic *rx = svc->createCharacteristic(
      RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new RxCallback());

  // Bluetooth servisi başlatılır ve cihaz bağlantıya hazır hâle getirilir.
  svc->start();
  BLEDevice::getAdvertising()->addServiceUUID(SERVICE_UUID);
  BLEDevice::startAdvertising();
}

// Araç hareket komutlarının sürekli kontrol edildiği ana döngüdür.
void loop() {
  switch (komut) {
    case 'F': surus(hiz, hiz);   break;   // İleri hareket.
    case 'B': surus(-hiz, -hiz); break;   // Geri hareket.
    case 'L': surus(-hiz, hiz);  break;   // Sola dönüş.
    case 'R': surus(hiz, -hiz); break;    // Sağa dönüş.
    default:  surus(0, 0);       break;   // Durma.
  }
  delay(10);
}