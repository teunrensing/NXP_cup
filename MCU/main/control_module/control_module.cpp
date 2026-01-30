// =============================================================
// control_module.cpp
// =============================================================
// This module now serves strictly as a helper for text-based
// command parsing. The main control loop has been moved to
// main.cpp to ensure better timing and thread safety.

#include "control_module.hpp"
#include <cstdio>
#include <cstring>
#include <cmath>

// -----------------------------
// Command Parser
// -----------------------------
// Updates the shared 'sysConfig' struct safely using the mutex.
// Supported keys: P, I, D, SPD_MIN, VIS_MIN, etc.

cmd_status_t processControlCommand(const char *cmd, char *replyBuf, size_t replyBufLen)
{
    if (!cmd || !replyBuf || replyBufLen == 0) return CMD_ERR_INTERNAL;

    // Skip leading spaces
    while (*cmd == ' ') cmd++;
    if (*cmd == 0) return CMD_ERR_SYNTAX;

    char keyword[32];
    float val_f = 0.0f;
    int items = sscanf(cmd, "SET %31s %f", keyword, &val_f);

    if (items == 2) {
        // Attempt to take the mutex (Wait up to 10ms)
        if (xSemaphoreTake(configMutex, pdMS_TO_TICKS(10)) == pdTRUE) {

            bool updated = true;
            if      (strcmp(keyword, "P") == 0) sysConfig.P = val_f;
            else if (strcmp(keyword, "I") == 0) sysConfig.I = val_f;
            else if (strcmp(keyword, "D") == 0) sysConfig.D = val_f;
            else if (strcmp(keyword, "SPD_MIN") == 0) sysConfig.min_speed = (uint32_t)val_f;
            else if (strcmp(keyword, "SPD_MAX") == 0) sysConfig.max_speed = (uint32_t)val_f;
            else if (strcmp(keyword, "VIS_MIN") == 0) sysConfig.vision_y_min = val_f;
            else if (strcmp(keyword, "VIS_MAX") == 0) sysConfig.vision_y_max = val_f;
            else if (strcmp(keyword, "A_BRK") == 0) sysConfig.alpha_brake = val_f;
            else if (strcmp(keyword, "A_THR") == 0) sysConfig.alpha_throttle = val_f;
            else if (strcmp(keyword, "C_BST") == 0) sysConfig.corner_boost = val_f;
            else if (strcmp(keyword, "C_THR") == 0) sysConfig.corner_threshold = (uint16_t)val_f;
            else updated = false;

            xSemaphoreGive(configMutex);

            if (updated) {
                snprintf(replyBuf, replyBufLen, "OK:%s=%.2f", keyword, val_f);
                return CMD_OK;
            } else {
                snprintf(replyBuf, replyBufLen, "ERR:Unknown Key %s", keyword);
                return CMD_ERR_UNKNOWN;
            }
        } else {
            // Could not get mutex (System busy)
            snprintf(replyBuf, replyBufLen, "ERR:System Busy");
            return CMD_ERR_TIMEOUT;
        }
    }

    // Handle "GET ALL"
    if (strncmp(cmd, "GET ALL", 7) == 0) {
        if (xSemaphoreTake(configMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            snprintf(replyBuf, replyBufLen,
                "P:%.2f I:%.2f D:%.2f Spd:%u-%u",
                sysConfig.P, sysConfig.I, sysConfig.D,
                (unsigned int)sysConfig.min_speed, (unsigned int)sysConfig.max_speed);
            xSemaphoreGive(configMutex);
            return CMD_OK;
        }
    }

    snprintf(replyBuf, replyBufLen, "ERR:Syntax");
    return CMD_ERR_SYNTAX;
}
