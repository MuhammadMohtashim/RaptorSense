#include <Arduino.h>

#define HC12_RX_PIN  4    
#define HC12_TX_PIN  5    
#define HC12_SET_PIN 1    

#define RGB_RED_PIN    6
#define RGB_GREEN_PIN  7
#define BUZZER_PIN     14
#define RELAY_PIN      15

enum ThreatLevel { CLEAR, WARNING, THREAT };
ThreatLevel currentThreat = CLEAR;

unsigned long lastPacketTime = 0;
const unsigned long TIMEOUT_THRESHOLD = 1500; 

void updateOutputs(ThreatLevel level) {
    switch(level) {
        case CLEAR:
            Serial.println("[AUDIT LOG] Status: CLEAR. Airspace uncompromised.");
            digitalWrite(RGB_GREEN_PIN, HIGH);
            digitalWrite(RGB_RED_PIN, LOW);
            digitalWrite(BUZZER_PIN, LOW);
            digitalWrite(RELAY_PIN, LOW);
            break;
            
        case WARNING:
            Serial.println("[AUDIT LOG] WARNING: Intermittent RF pulse detected. Tracking target entry...");
            digitalWrite(RGB_GREEN_PIN, LOW);
            digitalWrite(RGB_RED_PIN, HIGH); 
            digitalWrite(BUZZER_PIN, LOW); 
            digitalWrite(RELAY_PIN, LOW);  
            break;
            
        case THREAT:
            Serial.println("[AUDIT LOG] ALERT: THREAT CRITICAL. Target lock achieved. Actuating response layers!");
            digitalWrite(RGB_GREEN_PIN, LOW);
            digitalWrite(RGB_RED_PIN, HIGH);
            digitalWrite(BUZZER_PIN, HIGH); 
            digitalWrite(RELAY_PIN, HIGH);  
            break;
    }
}

void setup() {
    Serial.begin(115200);
    while(!Serial && millis() < 3000);

    Serial.println("\n=============================================");
    Serial.println("  NODE B: RAPTOR DETECTION STATION (ESP32-C6) ");
    Serial.println("=============================================");

    pinMode(HC12_SET_PIN, OUTPUT);
    pinMode(RGB_RED_PIN, OUTPUT);
    pinMode(RGB_GREEN_PIN, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(RELAY_PIN, OUTPUT);

    updateOutputs(CLEAR);

    // --- INTEGRITY CHECK ---
    Serial.println("[CHECK] Pinging HC-12 hardware on Serial1...");
    digitalWrite(HC12_SET_PIN, LOW); 
    delay(100);

    Serial1.begin(9600, SERIAL_8N1, HC12_RX_PIN, HC12_TX_PIN);
    delay(50);

    while(Serial1.available()) { Serial1.read(); }

    Serial1.print("AT\r\n");

    unsigned long startCheck = millis();
    String response = "";
    while (millis() - startCheck < 400) {
        while (Serial1.available()) {
            response += (char)Serial1.read();
        }
    }
    response.trim();

    if (response.indexOf("OK") != -1) {
        Serial.println("[SUCCESS] HC-12 detected and responding properly!");
    } else {
        Serial.println("***************************************************");
        Serial.println("[CRITICAL ERROR] Node B HC-12 failed to respond!");
        Serial.println("***************************************************");
        while(1) { delay(1000); } 
    }

    digitalWrite(HC12_SET_PIN, HIGH); 
    delay(100);
    Serial.println("[SYSTEM] Passive airspace monitoring online.");
}

void loop() {
    // Read raw input bytes directly to screen, skipping structural strictness
    while (Serial1.available()) {
        uint8_t incomingByte = Serial1.read();
        
        // Output ANY byte we hear so we know if the air has data
        if (isPrintable(incomingByte)) {
            Serial.printf("[RAW RF IN]: %c (0x%02X)\n", (char)incomingByte, incomingByte);
        } else {
            Serial.printf("[RAW RF IN]: . (0x%02X)\n", incomingByte);
        }

        // Maintain a simple sliding history buffer to check for the signature "DRN"
        static char history[4] = "???";
        history[0] = history[1];
        history[1] = history[2];
        history[2] = (char)incomingByte;
        history[3] = '\0';

        // Direct pattern match in the raw serial stream
        if (strcmp(history, "DRN") == 0) {
            unsigned long currentMillis = millis();
            unsigned long packetDelta = currentMillis - lastPacketTime;
            lastPacketTime = currentMillis;

            Serial.printf("\n[DETECTION] Match found! Drone signature captured. (Delta: %lu ms)\n", packetDelta);

            if (packetDelta <= 650) {
                if (currentThreat != THREAT) {
                    currentThreat = THREAT;
                    updateOutputs(THREAT);
                }
            } else {
                if (currentThreat != WARNING) {
                    currentThreat = WARNING;
                    updateOutputs(WARNING);
                }
            }
        }
    }

    // Airspace Dropdown Monitor
    if (millis() - lastPacketTime > TIMEOUT_THRESHOLD && currentThreat != CLEAR) {
        currentThreat = CLEAR;
        updateOutputs(CLEAR);
    }
}