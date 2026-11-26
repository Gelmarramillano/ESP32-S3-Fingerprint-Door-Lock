#include <Adafruit_Fingerprint.h>
#include <DFRobotDFPlayerMini.h>
#include <U8g2lib.h>

constexpr int FINGERPRINT_RX = 13;  // Connects to fingerprint TX
constexpr int FINGERPRINT_TX = 8;   // Connects to fingerprint RX
constexpr int PLAYER_RX = 17;       // Connects to DFPlayer TX
constexpr int PLAYER_TX = 18;       // Connects to DFPlayer RX
constexpr int RELAY_PIN = 10;
constexpr int BUZZER_PIN = 11;

constexpr int RELAY_ON = HIGH;
constexpr int RELAY_OFF = LOW;
constexpr int BUZZER_ON = HIGH;
constexpr int BUZZER_OFF = LOW;

constexpr uint16_t DENIED_TRACK = 1;
constexpr uint16_t GRANTED_TRACK = 2;
constexpr uint16_t RETRY_TRACK = 3;
constexpr uint8_t PLAYER_VOLUME = 30;

constexpr unsigned long UNLOCK_MS = 3000;
constexpr unsigned long BEEP_MS = 250;
constexpr unsigned long RETRY_WINDOW_MS = 10000;

HardwareSerial fingerprintSerial(2);
HardwareSerial playerSerial(1);
Adafruit_Fingerprint finger(&fingerprintSerial);
DFRobotDFPlayerMini player;

U8G2_SSD1309_128X64_NONAME0_F_4W_SW_SPI oled(
    U8G2_R0, 14, 15, 6, 7, 5);  // SCK, MOSI, CS, DC, RESET

bool readerReady = false;
bool playerReady = false;
bool waitForLift = false;
bool retryPending = false;
unsigned long firstNoMatchAt = 0;

void showMessage(const char* line1, const char* line2 = nullptr) {
  char message[32];

  if (line2 != nullptr) {
    snprintf(message, sizeof(message), "%s %s", line1, line2);
  } else {
    snprintf(message, sizeof(message), "%s", line1);
  }

  oled.clearBuffer();
  oled.setFont(u8g2_font_7x13B_tf);
if (oled.getStrWidth(message) > oled.getDisplayWidth()) {
  oled.setFont(u8g2_font_6x12_tf);
}
  oled.setFontPosBaseline();

  int x = (oled.getDisplayWidth() - oled.getStrWidth(message)) / 2;
  oled.drawStr(x, 37, message);
  oled.sendBuffer();
}

void beep() {
  digitalWrite(BUZZER_PIN, BUZZER_ON);
  delay(BEEP_MS);
  digitalWrite(BUZZER_PIN, BUZZER_OFF);
}

void playVoice(uint16_t track) {
  if (playerReady) {
    player.playMp3Folder(track);
  }
}

void grantAccess() {
  retryPending = false;
  showMessage("ACCESS", "GRANTED");

  digitalWrite(RELAY_PIN, RELAY_ON);
  unsigned long unlockedAt = millis();

  beep();
  playVoice(GRANTED_TRACK);

  while (millis() - unlockedAt < UNLOCK_MS) {
    delay(5);
  }
  digitalWrite(RELAY_PIN, RELAY_OFF);
}

void denyAccess() {
  retryPending = false;
  showMessage("ACCESS", "DENIED");
  beep();
  delay(120);
  beep();
  playVoice(DENIED_TRACK);
  delay(1000);
}

void promptRetry() {
  showMessage("TRY AGAIN", nullptr);
  playVoice(RETRY_TRACK);
  delay(1500);
}

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_OFF);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, BUZZER_OFF);

  Serial.begin(115200);

  oled.begin();
  showMessage("STARTING", "READER");

  fingerprintSerial.begin(57600, SERIAL_8N1,
                          FINGERPRINT_RX, FINGERPRINT_TX);
  playerSerial.begin(9600, SERIAL_8N1, PLAYER_RX, PLAYER_TX);
  delay(1000);

  readerReady = finger.verifyPassword();
  if (!readerReady) {
    showMessage("READER ERROR", nullptr);
    return;
  }

  playerReady = player.begin(playerSerial);
  if (playerReady) {
    player.volume(PLAYER_VOLUME);
  } else {
    Serial.println("DFPlayer unavailable. Check wiring and microSD.");
  }

  showMessage("PLACE YOUR FINGER", nullptr);
}

void loop() {
  delay(80);
  if (!readerReady) return;

  if (retryPending && millis() - firstNoMatchAt >= RETRY_WINDOW_MS) {
    retryPending = false;
  }

  uint8_t result = finger.getImage();

  if (waitForLift) {
    if (result == FINGERPRINT_NOFINGER) {
      waitForLift = false;
      showMessage("PLACE YOUR FINGER", nullptr);
    }
    return;
  }

  if (result == FINGERPRINT_NOFINGER) return;

  waitForLift = true;

  if (result == FINGERPRINT_OK) {
    result = finger.image2Tz();
    if (result == FINGERPRINT_OK) {
      result = finger.fingerFastSearch();
    }
  }

  if (result == FINGERPRINT_OK) {
    if (finger.fingerID == 1 || finger.fingerID == 2 || finger.fingerID == 3) {
      grantAccess();
    } else {
      denyAccess();  // A stored ID outside the allowed list
    }
  } else if (result == FINGERPRINT_NOTFOUND) {
    if (retryPending && millis() - firstNoMatchAt < RETRY_WINDOW_MS) {
      denyAccess();
    } else {
      retryPending = true;
      firstNoMatchAt = millis();
      promptRetry();
    }
  } else {
    promptRetry();
  }
}
