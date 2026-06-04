#include <Arduino.h>

#define HC12_RX_PIN  16   
#define HC12_TX_PIN  17   
#define HC12_SET_PIN 22   

struct __attribute__((packed)) TelemetryPacket {
    char signature[4];   // "DRN"
    uint32_t packetId;   // 4 bytes
};

uint32_t packetCounter = 0;

void setup() {
    Serial.begin(115200);
    while(!Serial && millis() < 3000); 

    Serial.println("\n=============================================");
    Serial.println("  NODE A: TARGET DRONE SIMULATOR (ESP32)     ");
    Serial.println("=============================================");

    // Configure HC-12 Control Pin
    pinMode(HC12_SET_PIN, OUTPUT);
    
    // --- INTEGRITY CHECK: VERIFY HC-12 PRESENCE ---
    Serial.println("[CHECK] Pinging HC-12 hardware on Serial2...");
    digitalWrite(HC12_SET_PIN, LOW); // Enter AT Command Mode
    delay(100); 

    Serial2.begin(9600, SERIAL_8N1, HC12_RX_PIN, HC12_TX_PIN);
    delay(50);

    // Clear any residual buffer noise
    while(Serial2.available()) { Serial2.read(); }

    // Send the diagnostic ping
    Serial2.print("AT\r\n");
    
    unsigned long startCheck = millis();
    String response = "";
    while (millis() - startCheck < 400) {
        while (Serial2.available()) {
            response += (char)Serial2.read();
        }
    }
    response.trim();

    if (response.indexOf("OK") != -1) {
        Serial.println("[SUCCESS] HC-12 detected and responding properly!");
    } else {
        Serial.println("***************************************************");
        Serial.println("[CRITICAL ERROR] Node A HC-12 failed to respond!");
        Serial.printf("Received raw: '%s'\n", response.c_str());
        Serial.println("Check: Tx/Rx wiring swapping, GND connection, or 5V Power.");
        Serial.println("***************************************************");
        while(1) { delay(1000); } // Halt execution
    }

    // Return to Transparent Data Transmission Mode
    digitalWrite(HC12_SET_PIN, HIGH); 
    delay(100);
    Serial.println("[SYSTEM] Transparent Mode active. Commencing broadcasts...");
}

void loop() {
    TelemetryPacket txData;
    strcpy(txData.signature, "DRN");
    txData.packetId = packetCounter++;

    Serial2.write((uint8_t*)&txData, sizeof(txData));
    Serial.printf("[TX LOG] [%lu ms] Broadcasted Packet ID: %u\n", millis(), txData.packetId);

    delay(500); 
}