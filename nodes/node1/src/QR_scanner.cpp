#include "QR_scanner.h"

// Private
void qrScanner::reset_buffer() {
	_buffer[0] = '\0';
	_len = 0;
}

// Public
void qrScanner::begin(int8_t rxPin, int8_t txPin) {
	_serial.begin(9600, SERIAL_8N1, rxPin, txPin);	
}

void qrScanner::start_scan() {
	// Discard old data
	while (_serial.available() > 0) {
		_serial.read();
	}

	reset_buffer();

	_scanning = true;
}

bool qrScanner::get_qrcode(char *code, uint32_t timeout_ms) {
    if (!_scanning) return false;

	Serial.println("QR CODE STARTED");

    uint32_t start = millis();
    while (millis() - start < timeout_ms) {
        while (_serial.available() > 0) {
            char c = _serial.read();
            if (c == '\r' || c == '\n' || c == '\0') {
                if (_len == 0) continue;
                _buffer[_len] = '\0';
                memcpy(code, _buffer, _len + 1);
                reset_buffer();
                _scanning = false;
                return true;
            }
            if (_len < QR_MAX_LEN) _buffer[_len++] = c;   // extra chars are dropped
        }
        delay(5);
    }
    return false;   // timed out; _scanning stays true so you can retry
}

