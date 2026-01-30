/*
 * CommunicationTask.h
 *
 *  Created on: 9 dec. 2025
 *      Author: Teun Rensing
 */
/*
 * CommunicationTask.h
 */

#ifndef COMMUNICATIONTASK_H_
#define COMMUNICATIONTASK_H_

#include "Uart.h"
#include <stdint.h>

// Protocol Constants (Must match Coral)
#define START_BYTE  0xFF
#define STOP_BYTE   0xFE
#define VISION_BYTE 0x01
#define PID_BYTE    0x02
#define STATUS_BYTE 0x04

class CommunicationTask {
public:
    CommunicationTask(Uart* uart_driver);
    virtual ~CommunicationTask();

    void init();
    void tick();

    // Data getters (for your Control/Motor tasks to read)
    int16_t getVisionX() const { return _visionX; }
    int16_t getVisionY() const { return _visionY; }

    // Data setters (for your Control task to update telemetry)
    void updateTelemetry(int16_t p_st, int16_t i_st, int16_t d_st,
                         int16_t p_acc, int16_t i_acc, int16_t d_acc,
                         int16_t speed);

private:
    Uart* _uart;

    // RX State Machine
    enum State {
        IDLE,
        WAIT_TYPE,
        WAIT_PAYLOAD,
        WAIT_STOP
    } _state;

    uint8_t _packetType;
    uint8_t _rxBuffer[20];
    uint8_t _rxIndex;
    uint8_t _bytesExpected;

    // Data Storage
    int16_t _visionX;
    int16_t _visionY;

    // Internal Helpers
    void processByte(uint8_t byte);
    void handlePacket();
    void sendStatusPacket();

    // Telemetry Data to send back
    struct {
        int16_t p_st, i_st, d_st;
        int16_t p_acc, i_acc, d_acc;
        int16_t speed;
    } _telemetry;

    uint32_t _lastSendTime;
};

#endif /* COMMUNICATIONTASK_H_ */
