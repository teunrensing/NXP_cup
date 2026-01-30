// =============================================================
// control_module.h
// =============================================================
#ifndef CONTROL_MODULE_H
#define CONTROL_MODULE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// FreeRTOS & Hardware Headers
#include "FreeRTOS.h"
#include "semphr.h"     // Required for SemaphoreHandle_t
#include "queue.h"      // Required for QueueHandle_t
#include "CtimerServo.h"

// -------------------------------------------------------------
// 1. Shared Data Structures
// -------------------------------------------------------------

// Vision Data Packet
typedef struct {
    uint16_t X;
    uint16_t Y;
    bool marker;
} track_t;

// Live Telemetry (Read by UART Task, Written by Control Task)
typedef struct {
    float smoothed_sight;
    int16_t raw_error;
    float lookahead_factor;
    float braking_factor;
    int32_t pid_output;
    int32_t steering_pwm;
    uint32_t speed_pwm;
    uint32_t loop_time_ms;
} Telemetry_t;

// System Configuration (Protected by Mutex)
// NOTE: This definition is moved here from main.cpp so all files agree.
typedef struct {
    float P, I, D;
    float alpha_brake, alpha_throttle;
    float steeringGamma, speedGamma;
    uint32_t min_speed, max_speed;
    float vision_y_min, vision_y_max;
    float corner_boost;
    uint16_t corner_threshold;
} SystemConfig_t;

// -------------------------------------------------------------
// 2. Global Externs (The "Real" instances are in main.cpp)
// -------------------------------------------------------------

// Hardware
extern CtimerServo steeringServo;
extern CtimerServo motorServo;
extern QueueHandle_t TrackPosQueue;

// Synchronization & State
extern SystemConfig_t sysConfig;        // The struct instance
extern SemaphoreHandle_t configMutex;   // The lock
extern volatile Telemetry_t telemetry;  // Live data

// -------------------------------------------------------------
// 3. Command Parser Interface
// -------------------------------------------------------------
typedef enum {
    CMD_OK = 0,
    CMD_ERR_SYNTAX,
    CMD_ERR_UNKNOWN,
    CMD_ERR_INTERNAL,
    CMD_ERR_TIMEOUT
} cmd_status_t;

// Parses text commands like "SET P 2.5" and updates SystemConfig_t safely
cmd_status_t processControlCommand(const char *cmd, char *replyBuf, size_t replyBufLen);

#endif // CONTROL_MODULE_H
