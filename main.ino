#include <SPI.h>
#include <MFRC522.h>

// ---------------- Pin Definitions ----------------
#define SS_PIN 10      // SPI Slave Select (SDA) for MFRC522
#define RST_PIN 9      // Reset pin for MFRC522
#define RELAY_PIN A5   // Relay control pin (active LOW in current state logic)
#define RED 6          // Red status LED pin
#define GREEN 7        // Green status LED pin

// ---------------- RFID & Security Config ----------------
MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

// Authorized 4-byte UID for the valid tag
byte keyTagUID[4] = {0xE9, 0xB0, 0xB8, 0xE3};

// Sector 1 trailer block (Sector 1 spans blocks 4..7; block 7 holds Key A, access bits, and Key B)
byte trailerBlock = 7;

// Expected 6-byte Key A for the authorized sector (protects against basic UID-only clones)
byte customKeyA[6] = {0x13, 0x37, 0xC0, 0xDE, 0xAB, 0xCD};

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();

  // Load the expected custom Key A into the MIFARE_Key struct used for authentication
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = customKeyA[i];
  }

  // Configure output pins and set safe idle/locked state
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(RED, OUTPUT);

  digitalWrite(RELAY_PIN, HIGH); // Relay off / door locked (assuming active-LOW relay module)
  digitalWrite(RED, HIGH);       // Red LED on to indicate locked/standby state
  digitalWrite(GREEN, LOW);      // Green LED off

  Serial.println("System ready. Tap RFID/NFC Tag on reader...");
}

void loop() {
  // Poll until a new card is detected and its UID/SAK serial data is read
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  // Start timing right after card serial is read
  unsigned long startTime = millis();

  // Step 1: Check whether the scanned 4-byte UID matches the allowed tag
  bool uidMatch = (rfid.uid.uidByte[0] == keyTagUID[0] &&
                   rfid.uid.uidByte[1] == keyTagUID[1] &&
                   rfid.uid.uidByte[2] == keyTagUID[2] &&
                   rfid.uid.uidByte[3] == keyTagUID[3]);

  // Step 2: Only authenticate with Key A if the UID already matches
  bool keyMatch = false;
  if (uidMatch) {
    MFRC522::StatusCode status = rfid.PCD_Authenticate(
      MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &key, &(rfid.uid));
    keyMatch = (status == MFRC522::STATUS_OK);
  }

  if (uidMatch && keyMatch) {
    // Both UID and sector Key A verified -> grant access
    unsigned long unlockLatency = millis() - startTime;

    Serial.println("Access granted (UID + sector key verified). Unlocking...");
    Serial.print("Unlock processing latency: ");
    Serial.print(unlockLatency);
    Serial.println(" ms");

    // Energize relay to unlock and switch LEDs to green
    digitalWrite(RELAY_PIN, LOW);
    digitalWrite(GREEN, HIGH);
    digitalWrite(RED, LOW);

    // Keep door unlocked for 2 seconds (blocking delay; replace with millis() if non-blocking tasks are added)
    delay(2000);

    // Return to locked state
    digitalWrite(RELAY_PIN, HIGH);
    digitalWrite(RED, HIGH);
    digitalWrite(GREEN, LOW);
    Serial.println("Door locked.");
  } else if (uidMatch && !keyMatch) {
    // UID matches an authorized tag, but Key A authentication failed (e.g., UID clone without matching sector key)
    Serial.println("UID matched but sector key auth FAILED — likely a cloned card. Access denied.");

    // Blink red LED twice to signal rejected auth (note: LED logic here toggles LOW/HIGH)
    digitalWrite(RED, LOW);  delay(250);
    digitalWrite(RED, HIGH); delay(250);
    digitalWrite(RED, LOW);  delay(250);
    digitalWrite(RED, HIGH);
  } else {
    // Unknown UID -> deny access and print scanned UID bytes in hex for debugging
    Serial.print("Access denied! Unrecognized UID: ");
    digitalWrite(RED, LOW);  delay(250);
    digitalWrite(RED, HIGH); delay(250);
    digitalWrite(RED, LOW);  delay(250);
    digitalWrite(RED, HIGH);

    for (int i = 0; i < rfid.uid.size; i++) {
      Serial.print(rfid.uid.uidByte[i] < 0x10 ? " 0" : " ");
      Serial.print(rfid.uid.uidByte[i], HEX);
    }
    Serial.println();
  }

  // Halt communication with the current PICC and stop encryption on the reader
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
