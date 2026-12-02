#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 10
#define RST_PIN 9
#define RELAY_PIN A5
#define RED 6
#define GREEN 7

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

byte keyTagUID[4] = {0xE9, 0xB0, 0xB8, 0xE3};
byte trailerBlock = 7;
byte customKeyA[6] = {0x13, 0x37, 0xC0, 0xDE, 0xAB, 0xCD}; 

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();

  for (byte i = 0; i < 6; i++) key.keyByte[i] = customKeyA[i]; // load the custom key

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(RED, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);
  digitalWrite(RED, HIGH);
  digitalWrite(GREEN, LOW);

  Serial.println("System ready. Tap RFID/NFC Tag on reader...");
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  // Start timing right after card serial is read
  unsigned long startTime = millis();

  bool uidMatch = (rfid.uid.uidByte[0] == keyTagUID[0] &&
                    rfid.uid.uidByte[1] == keyTagUID[1] &&
                    rfid.uid.uidByte[2] == keyTagUID[2] &&
                    rfid.uid.uidByte[3] == keyTagUID[3]);

  bool keyMatch = false;
  if (uidMatch) {
    MFRC522::StatusCode status = rfid.PCD_Authenticate(
      MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &key, &(rfid.uid));
    keyMatch = (status == MFRC522::STATUS_OK);
  }

  if (uidMatch && keyMatch) {
    // Measure total processing latency up to the moment of unlocking
    unsigned long unlockLatency = millis() - startTime;
    
    Serial.println("Access granted (UID + sector key verified). Unlocking...");
    Serial.print("Unlock processing latency: ");
    Serial.print(unlockLatency);
    Serial.println(" ms");

    digitalWrite(RELAY_PIN, LOW);
    digitalWrite(GREEN, HIGH);
    digitalWrite(RED, LOW);
    
    delay(2000);
    
    digitalWrite(RELAY_PIN, HIGH);
    digitalWrite(RED, HIGH);
    digitalWrite(GREEN, LOW);
    Serial.println("Door locked.");
  } else if (uidMatch && !keyMatch) {
    Serial.println("UID matched but sector key auth FAILED — likely a cloned card. Access denied.");
    digitalWrite(RED, LOW); delay(250); digitalWrite(RED, HIGH); delay(250);
    digitalWrite(RED, LOW); delay(250); digitalWrite(RED, HIGH);
  } else {
    Serial.print("Access denied! Unrecognized UID: ");
    digitalWrite(RED, LOW); delay(250); digitalWrite(RED, HIGH); delay(250);
    digitalWrite(RED, LOW); delay(250); digitalWrite(RED, HIGH);
    for (int i = 0; i < rfid.uid.size; i++) {
      Serial.print(rfid.uid.uidByte[i] < 0x10 ? " 0" : " ");
      Serial.print(rfid.uid.uidByte[i], HEX);
    }
    Serial.println();
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}