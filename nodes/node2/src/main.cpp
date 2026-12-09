#include <Arduino.h>
#include "esp_system.h"
#include "node.h"
#include "app_config.h"
#include "camera.h"
#include "SpotlightController.h"
#include "espnow_protocol.h"

// PINS
#define LIGHT_EN_PIN 43

SpotlightController light;
static bool camera_init_fail = false;

// Functions
void commandHandler(uint32_t requestId, const char* command, const uint8_t* params);
void warm_up(uint8_t n);

void setup() {
    Serial.begin(115200);
    delay(3000);

    light.begin(LIGHT_EN_PIN);

    if (!camera::begin()) {
        Serial.println("Camera init failed");
        camera_init_fail = true;
    }

    if (!espnowBegin()) {
        Serial.println("Initializing espnow radio failed");
        // Try again in 5s
        delay(5000);
        esp_restart();
    }

    if (!openCommunication()) {
        Serial.println("Initializing communication failed");
        delay(5000);
        esp_restart();
    }

    // Register nodes own handler function
    setRequestHandler(commandHandler);
}

void loop() {
    handleRequest();
    delay(10);
}

void commandHandler(uint32_t requestId, const char* command, const uint8_t* params) {
    if (strcmp(command, "abort") == 0) {
        sendOk(requestId);
        // Abort work (does nothing right now)
        Serial.println("Work aborted");
        return;
    }

    if (strcmp(command, "restart_esp") == 0) {
        sendOk(requestId);
        delay(200);
        esp_camera_deinit();
        esp_restart();
    }
    
    if (camera_init_fail) {
        sendError(requestId, CAMERA_INIT_FAILED);
        return;
    }

    else if (strcmp(command, "send_image") == 0) {
        sendOk(requestId);

        // Flash on
        light.on();
        delay(100);
        warm_up((uint8_t)3);
        // Take a picture
        camera_fb_t* fb = esp_camera_fb_get();
        if (!fb) {
            sendError(requestId, IMAGE_CAPTURE_FAILED);
            return;
        }
        // Flash off
        light.off();
        
        // Send the image
        if (!sendData(fb->buf, fb->len)) {
            Serial.println("Error: Sending image failed.");
        }

        // Return/remove picture
        // Needs to be done before taking another picture
        esp_camera_fb_return(fb);

        return;
    }
    else {
        //unknown command
        sendError(requestId, UNKNOWN_COMMAND);
        return;
    }
}

/**
 * @brief Takes n pictures so the camera camn calibrate.
 * @param n The amount of pictures that should be discarded.
 */
void warm_up(uint8_t n) {
    for (uint8_t i = 0; i < n; i++){
        camera_fb_t* fb = esp_camera_fb_get();
        if (fb){
            esp_camera_fb_return(fb);
        }
        delay(100);
    }
}