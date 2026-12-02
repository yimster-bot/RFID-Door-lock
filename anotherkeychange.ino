#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 10
#define RST_PIN 9
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

byte sector = 1;
byte trailerBlock = 7;

// The NEW custom key you want to write back to the card
byte newKeyA[6] = {0x13, 0x37, 0xC0, 0xDE, 0xAB, 0xCD};

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();

  // Authenticate using the current factory default key (0xFF)
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = 0xFF;
  }

  Serial.println("Tap the card to change Key A back to your custom key...");
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  // Authenticate with the default key first
  MFRC522::StatusCode status = rfid.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &key, &(rfid.uid));

  if (status != MFRC522::STATUS_OK) {
    Serial.print("Auth failed: ");
    Serial.println(rfid.GetStatusCodeName(status));
    return;
  }

  // Build the new trailer block: your custom Key A + standard access bits + Key B (FF...)
  byte trailerData[16];
  for (byte i = 0; i < 6; i++) trailerData[i] = newKeyA[i];       // Custom Key A
  trailerData[6] = 0xFF; trailerData[7] = 0x07; trailerData[8] = 0x80; trailerData[9] = 0x69; // Default access bits
  for (byte i = 10; i < 16; i++) trailerData[i] = 0xFF;           // Key B stays default

  status = rfid.MIFARE_Write(trailerBlock, trailerData, 16);
  if (status == MFRC522::STATUS_OK) {
    Serial.println("Key changed successfully! Sector key is now your custom key.");
  } else {
    Serial.print("Write failed: ");
    Serial.println(rfid.GetStatusCodeName(status));
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  while (true); 
}