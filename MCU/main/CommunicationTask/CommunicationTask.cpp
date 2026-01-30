/*
 * CommunicationTask.cpp
 *
 *  Created on: 9 dec. 2025
 *      Author: Teun Rensing
 */
/*
 * CommunicationTask.cpp
 */

#include "CommunicationTask.h"

CommunicationTask::CommunicationTask(Uart* uart_driver) :
    _uart(uart_driver), _state(IDLE), _rxIndex(0),
    _visionX(0), _visionY(0), _lastSendTime(0)
{
    // Initialize telemetry with zeros
    _telemetry = {0, 0, 0, 0, 0, 0, 0};
}

CommunicationTask::~CommunicationTask() {}

void CommunicationTask::init() {
    if (_uart) {
        _uart->init(115200); // Must match Coral Serial(..., B115200)
    }
}

void CommunicationTask::updateTelemetry(int16_t p_st, int16_t i_st, int16_t d_st,
                                        int16_t p_acc, int16_t i_acc, int16_t d_acc,
                                        int16_t speed) {
    _telemetry.p_st = p_st;
    _telemetry.i_st = i_st;
    _telemetry.d_st = d_st;
    _telemetry.p_acc = p_acc;
    _telemetry.i_acc = i_acc;
    _telemetry.d_acc = d_acc;
    _telemetry.speed = speed;
}

void CommunicationTask::tick() {
    if (!_uart) return;

    // 1. Process Incoming Data
    while (_uart->available()) {
        processByte(_uart->readchar());
    }

    // 2. Periodic Send (e.g., every 33ms for ~30Hz, or simply every loop)
    // For simplicity here, we send every time we are called,
    // but in a real loop you might want a non-blocking timer check here.
    // Example:
    // static uint32_t counter = 0;
    // if(counter++ > 10000) { sendStatusPacket(); counter = 0; }

    // Ideally, call sendStatusPacket() based on a timer in your main loop.
}

void CommunicationTask::processByte(uint8_t byte) {
    switch (_state) {
    case IDLE:
        if (byte == START_BYTE) {
            _state = WAIT_TYPE;
        }
        break;

    case WAIT_TYPE:
        _packetType = byte;
        _rxIndex = 0;

        // Determine payload size based on type
        if (_packetType == VISION_BYTE) {
            // Coral sends: START, VISION, XH, XL, StartStop, YH, YL, STOP
            // Payload = XH, XL, SS, YH, YL (5 bytes)
            _bytesExpected = 5;
            _state = WAIT_PAYLOAD;
        }
        else if (_packetType == PID_BYTE) {
            // Coral sends: START, PID, MODE, Gamma(2), Gamma(2), Max(2), Min(2), P(2), I(2), D(2), STOP
            // Payload = 1 + 2 + 2 + 2 + 2 + 2 + 2 + 2 = 15 bytes
            _bytesExpected = 15;
            _state = WAIT_PAYLOAD;
        }
        else {
            _state = IDLE; // Unknown type
        }
        break;

    case WAIT_PAYLOAD:
        _rxBuffer[_rxIndex++] = byte;
        if (_rxIndex >= _bytesExpected) {
            _state = WAIT_STOP;
        }
        break;

    case WAIT_STOP:
        if (byte == STOP_BYTE) {
            handlePacket();
        }
        _state = IDLE; // Always reset after check
        break;
    }
}

void CommunicationTask::handlePacket() {
    if (_packetType == VISION_BYTE) {
        // Payload: [XH, XL, StartStop, YH, YL]
        uint8_t xh = _rxBuffer[0];
        uint8_t xl = _rxBuffer[1];
        // uint8_t ss = _rxBuffer[2]; // StartStop flag
        uint8_t yh = _rxBuffer[3];
        uint8_t yl = _rxBuffer[4];

        _visionX = (int16_t)((xh << 8) | xl);
        _visionY = (int16_t)((yh << 8) | yl);

        // Respond immediately with Status? Or wait for timer?
        // Usually good to reply to keep sync.
        sendStatusPacket();
    }
    else if (_packetType == PID_BYTE) {
        // Parse PID values here if you need to update global control params
        // Example: uint8_t mode = _rxBuffer[0];
        // ...
    }
}

void CommunicationTask::sendStatusPacket() {
    // Protocol: START(1) + TYPE(1) + PAYLOAD(14) + STOP(1) = 17 bytes
    uint8_t buffer[17];
    int idx = 0;

    buffer[idx++] = START_BYTE;
    buffer[idx++] = STATUS_BYTE;

    // Helper lambda or macro to push 16-bit
    auto push16 = [&](int16_t val) {
        buffer[idx++] = (val >> 8) & 0xFF; // High
        buffer[idx++] = val & 0xFF;        // Low
    };

    push16(_telemetry.p_st);
    push16(_telemetry.i_st);
    push16(_telemetry.d_st);
    push16(_telemetry.p_acc); // Or Echo X
    push16(_telemetry.i_acc);
    push16(_telemetry.d_acc);
    push16(_telemetry.speed);

    buffer[idx++] = STOP_BYTE;

    // Send buffer
    for (int i = 0; i < 17; i++) {
        _uart->writechar(buffer[i]);
    }
}

