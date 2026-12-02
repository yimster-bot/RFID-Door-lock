#include <SPI.h>
#include <MFRC522.h>

// ---------------- Pin Definitions ----------------
#define SS_PIN 10      // SPI Slave Select (SDA) for MFRC522
#define RST_PIN 9      // Reset pin for MFRC522

// ---------------- RFID & Key Config ----------------
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

// Target MIFARE Classic sector (Sector 1 = blocks 4, 5, 6, and trailer block 7)
byte sector = 1;
byte trailerBlock = 7;

// New 6-byte Key A to write into bytes 0..5 of the sector trailer block
// Note: As written, this switches a default (FF...) sector to a custom key
byte newKeyA[6] = {0x13, 0x37, 0xC0, 0xDE, 0xAB, 0xCD};

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();

  // Load the current key required to authenticate with the target sector first
  // (0xFF... = factory default; replace with current custom key when resetting back to default)
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = 0xFF;
  }

  Serial.println("Tap the card to change Key A to the custom key...");
}

void loop() {
  // Wait until a card is present and its UID/serial data is read
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  // Authenticate with Key A on the target trailer block before writing
  MFRC522::StatusCode status = rfid.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &key, &(rfid.uid));

  if (status != MFRC522::STATUS_OK) {
    Serial.print("Auth failed: ");
    Serial.println(rfid.GetStatusCodeName(status));
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return;
  }

  // Assemble the 16-byte sector trailer block:
  // - Bytes 0..5:   New Key A
  // - Bytes 6..9:   Access bits / user byte (FF 07 80 69 = default MIFARE Classic transport config)
  // - Bytes 10..15: Key B (kept at factory default 0xFF)
  byte trailerData[16];
  for (byte i = 0; i < 6; i++) {
    trailerData[i] = newKeyA[i];
  }
  trailerData[6] = 0xFF;
  trailerData[7] = 0x07;
  trailerData[8] = 0x80;
  trailerData[9] = 0x69;
  for (byte i = 10; i < 16; i++) {
    trailerData[i] = 0xFF;
  }

  // Write the updated trailer block to the card
  status = rfid.MIFARE_Write(trailerBlock, trailerData, 16);
  if (status == MFRC522::STATUS_OK) {
    Serial.println("Key changed successfully! Sector key is now updated.");
  } else {
    Serial.print("Write failed: ");
    Serial.println(rfid.GetStatusCodeName(status));
  }

  // Halt card communication, stop crypto session, and lock execution until reset
  // (prevents accidentally re-writing the same card if held against the reader)
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  while (true) {}
}
