#include <Arduino.h>
#include "esp_system.h"
#include "espnow_protocol.h"
#include "node.h"
#include "Buttons.h"
#include "Display.h"


// INTERNAL BTNS
#define BTN1 0
#define BTN2 1
#define BTN3 2

Buttons btn;
uint8_t button_pins[3] = {43, 44, 0};
Display disp;

bool display_is_working = true;
char *btn_message[3];

uint8_t nr_of_series = 0;
uint8_t series_ids[10];

bool running = false;

// Functions
void commandHandler(uint32_t requestId, const char* command, const uint8_t* params);

void setup() {
    Serial.begin(115200);
    delay(3000);

    btn.begin(button_pins);

    if (!disp.begin()) {
        Serial.println("Display initialization failed");
        display_is_working = false;
    }

    if (!espnowBegin()){
        Serial.println("Error: Espnow radio initilizing failed. Restart in 5 sec");
        delay(5000);
        esp_restart();
    }
    
    if (!openCommunication()){
        Serial.println("Error: Initilizing communication failed.");
        delay(5000);
        esp_restart();
    }

    if (display_is_working){
        DisplayMessages::button(STATUS_READY, START_SCREEN, btn_message);

        disp.set_header("Ready");
        disp.set_button(btn_message);
        disp.set_message(DisplayMessages::ready(START_SCREEN));
    }

    // Register nodes own handler function
    setRequestHandler(commandHandler);
}

void loop() {    
    if (btn.pressed(BTN1)) {
        sendButton(EspNowProtocol::ButtonId::Start);
    }
    if (btn.pressed(BTN2)) {
        sendButton(EspNowProtocol::ButtonId::Series);
    }
    if (btn.pressed(BTN3)) {
        sendButton(EspNowProtocol::ButtonId::Abort);
    }

    handleRequest();
    delay(10);
}

void commandHandler(uint32_t requestId, const char* command, const uint8_t* params) {
    if (strcmp(command, "abort") == 0) {
        sendOk(requestId);
        // Abort work (does nothing right now)
        Serial.println("Work aborted");
        running = false;
        return;
    }

    if (strcmp(command, "restart_esp") == 0) {
        sendOk(requestId);
        delay(200);
        esp_restart();
    }

    if (!display_is_working) {
        sendError(requestId, DISPLAY_INIT_FAILED);
        return;
    }

    if (strcmp(command, "display") == 0) {
        /**
         * Structrue: params[0]: Status code (e.g. error), params[1]: message code.
         * These are coupled to the codes defined in espnow_protocol.
         */
        Serial.printf("# of series: %d\n", nr_of_series);
        if (!params[0]) {
            sendError(requestId, INCORRECT_PARAMS);
            return;
        }
        sendOk(requestId);
        running = false;
        if (params[0] == STATUS_ERROR) {
            DisplayMessages::button(STATUS_ERROR, btn_message);
            // Display header and message
            disp.set_header("Error");
            disp.set_button(btn_message);
            disp.set_message(DisplayMessages::error(params[1]));
        }

        else if (params[0] == STATUS_READY) {
            DisplayMessages::button(STATUS_READY, params[1], btn_message);

            disp.set_header("Ready");
            disp.set_button(btn_message);
            disp.set_message(DisplayMessages::ready(params[1]));
        }

        else if (params[0] == STATUS_RUNNING) {
            DisplayMessages::button(STATUS_RUNNING, btn_message);

            disp.set_header("Running");
            disp.set_button(btn_message);
            disp.set_message(DisplayMessages::running(params[1]));
        }

        return;
    }

    else if (strcmp(command, "get_series_start") == 0) {
        if (!params[0]) {
            sendError(requestId, INCORRECT_PARAMS);
            return;
        }
        nr_of_series = params[0];
        sendOk(requestId);
    }

    // params[0] index of series. params[1] series id
    else if (strcmp(command, "get_series") == 0) {
        if (!params[1]) {
            sendError(requestId, INCORRECT_PARAMS);
            return;
        }
        series_ids[params[0]] = params[1];
        sendOk(requestId);
    }

    else if (strcmp(command, "choose_series") == 0) {
        sendOk(requestId);
        disp.choose_series(nr_of_series, series_ids);
        btn_message[0] = "OK"; btn_message[1] = "-->"; btn_message[2] = "Abort";
        disp.set_button(btn_message);

        int j = 0;
        disp.mark_series(j, series_ids[j]);
        running = true;
        while (true) {
            if (btn.pressed(BTN1)) {
                sendResponseValue(requestId, series_ids[j%nr_of_series]);
                return;
            }
            if (btn.pressed(BTN2)) {
                disp.unmark_series(j%nr_of_series, series_ids[j%nr_of_series]);
                delay(10);
                j += 1;
                disp.mark_series(j%nr_of_series, series_ids[j%nr_of_series]);
            }
            if (btn.pressed(BTN3)) {
                sendButton(EspNowProtocol::ButtonId::Abort);
                return;
            }
            delay(10);
            handleRequest();
            if (!running)
                return;
        }
    }

    else if (strcmp(command, "series_info") == 0) {
        sendOk(requestId);
        DisplayMessages::button(STATUS_READY, btn_message);

        disp.set_header("Series info");
        char message[100];
        snprintf(message, sizeof(message), "Series %u has %u plants. Press OK to start\n", params[0], params[1]);
        disp.set_message(message);
        disp.set_button(btn_message);

        return;
    }

    else {
        //unknown command
        sendError(requestId, UNKNOWN_COMMAND);
        return;
    }
}