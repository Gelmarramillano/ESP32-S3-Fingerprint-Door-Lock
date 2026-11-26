#include <Adafruit_Fingerprint.h>

constexpr int FINGERPRINT_RX = 13;
constexpr int FINGERPRINT_TX = 8;
constexpr uint16_t FINGERPRINT_ID = 1;

HardwareSerial fingerprintSerial(2);
Adafruit_Fingerprint finger(&fingerprintSerial);

uint8_t waitForImage() {
  uint8_t result;
  do {
    result = finger.getImage();
    delay(100);
  } while (result == FINGERPRINT_NOFINGER);

  return result;
}

uint8_t enrollFingerprint() {
  Serial.println("Place your finger on the sensor.");
  uint8_t result = waitForImage();
  if (result != FINGERPRINT_OK) return result;

  result = finger.image2Tz(1);
  if (result != FINGERPRINT_OK) return result;

  Serial.println("Remove your finger.");
  do {
    delay(100);
    result = finger.getImage();
  } while (result == FINGERPRINT_OK);
  if (result != FINGERPRINT_NOFINGER) return result;

  Serial.println("Place the same finger again.");
  result = waitForImage();
  if (result != FINGERPRINT_OK) return result;

  result = finger.image2Tz(2);
  if (result != FINGERPRINT_OK) return result;

  result = finger.createModel();
  if (result != FINGERPRINT_OK) return result;

  return finger.storeModel(FINGERPRINT_ID);
}

void setup() {
  Serial.begin(115200);
  fingerprintSerial.begin(57600, SERIAL_8N1,
                          FINGERPRINT_RX, FINGERPRINT_TX);
  delay(1000);

  if (!finger.verifyPassword()) {
    Serial.println("Reader did not respond. Check wiring and baud rate.");
    return;
  }

  Serial.println("Reader connected. Type E and press Send to enroll.");

  while (true) {
    int command = Serial.read();
    if (command == 'E' || command == 'e') break;
    delay(20);
  }

  uint8_t result = enrollFingerprint();
  if (result == FINGERPRINT_OK) {
    Serial.print("Fingerprint saved as ID ");
    Serial.println(FINGERPRINT_ID);
  } else {
    Serial.print("Enrollment failed. Error: 0x");
    Serial.println(result, HEX);
    Serial.println("Reset the ESP32 to try again.");
  }
}

void loop() {}
