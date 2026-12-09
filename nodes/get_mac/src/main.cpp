#include <WiFi.h>

void setup() {
    Serial.begin(115200);
    WiFi.begin();
}

void loop() {
    Serial.print("ESP32 MAC Address: ");
    Serial.println(WiFi.macAddress());
    delay(1000);
}