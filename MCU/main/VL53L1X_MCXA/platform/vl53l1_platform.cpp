#include "vl53l1_platform.h"
#include "I2C.h"
#include <string.h>
#include <time.h>
#include <math.h>
#include <stdint.h>

// Pointer to the I2C instance (default to NULL)
static I2C *i2c_instance = NULL;

// Function to set the I2C instance
void VL53L1_SetI2CInstance(I2C *i2c) {
    i2c_instance = i2c;
}

int8_t VL53L1_WriteMulti(uint16_t dev, uint16_t index, uint8_t *pdata, uint32_t count) {
    if (i2c_instance == NULL) {
        return -1;  // Error: I2C instance not set
    }

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->write(pdata, count);
    i2c_instance->endTransmission(true);

    return 0;
}

int8_t VL53L1_ReadMulti(uint16_t dev, uint16_t index, uint8_t *pdata, uint32_t count) {
    if (i2c_instance == NULL) {
        return -1;  // Error: I2C instance not set
    }

    uint8_t bytes_read = count;

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->endTransmission(false);

    i2c_instance->requestFrom((uint8_t)(dev >> 1), count);
    while (i2c_instance->available() < count);

    i2c_instance->read(pdata, &bytes_read);
    if (bytes_read < count) {
        return -1;
    }

    return 0;
}

int8_t VL53L1_WrByte(uint16_t dev, uint16_t index, uint8_t data) {
    if (i2c_instance == NULL) {
        return -1;
    }

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->write(data);
    i2c_instance->endTransmission(true);

    return 0;
}

int8_t VL53L1_WrWord(uint16_t dev, uint16_t index, uint16_t data) {
    if (i2c_instance == NULL) {
        return -1;
    }

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->write((uint8_t)(data >> 8));
    i2c_instance->write((uint8_t)(data & 0xFF));
    i2c_instance->endTransmission(true);

    return 0;
}

int8_t VL53L1_WrDWord(uint16_t dev, uint16_t index, uint32_t data) {
    if (i2c_instance == NULL) {
        return -1;
    }

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->write((uint8_t)(data >> 24));
    i2c_instance->write((uint8_t)(data >> 16));
    i2c_instance->write((uint8_t)(data >> 8));
    i2c_instance->write((uint8_t)(data & 0xFF));
    i2c_instance->endTransmission(true);

    return 0;
}

int8_t VL53L1_RdByte(uint16_t dev, uint16_t index, uint8_t *data) {
    if (i2c_instance == NULL) {
        return -1;
    }

    uint8_t bytes_read = 1;

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->endTransmission(false);

    i2c_instance->requestFrom((uint8_t)(dev >> 1), 1);
    while (i2c_instance->available() < 1);

    i2c_instance->read(data, &bytes_read);
    if (bytes_read < 1) {
        return -1;
    }

    return 0;
}

int8_t VL53L1_RdWord(uint16_t dev, uint16_t index, uint16_t *data) {
    if (i2c_instance == NULL) {
        return -1;
    }

    uint8_t buffer[2];
    uint8_t bytes_read = 2;

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->endTransmission(false);

    i2c_instance->requestFrom((uint8_t)(dev >> 1), 2);
    while (i2c_instance->available() < 2);

    i2c_instance->read(buffer, &bytes_read);
    if (bytes_read < 2) {
        return -1;
    }

    *data = (buffer[0] << 8) | buffer[1];
    return 0;
}

int8_t VL53L1_RdDWord(uint16_t dev, uint16_t index, uint32_t *data) {
    if (i2c_instance == NULL) {
        return -1;
    }

    uint8_t buffer[4];
    uint8_t bytes_read = 4;

    i2c_instance->beginTransmission((uint8_t)(dev >> 1));
    i2c_instance->write((uint8_t)(index >> 8));
    i2c_instance->write((uint8_t)(index & 0xFF));
    i2c_instance->endTransmission(false);

    i2c_instance->requestFrom((uint8_t)(dev >> 1), 4);
    while (i2c_instance->available() < 4);

    i2c_instance->read(buffer, &bytes_read);
    if (bytes_read < 4) {
        return -1;
    }

    *data = (buffer[0] << 24) | (buffer[1] << 16) | (buffer[2] << 8) | buffer[3];
    return 0;
}

int8_t VL53L1_WaitMs(uint16_t dev, int32_t wait_ms) {
    vTaskDelay(pdMS_TO_TICKS(wait_ms));
    return 0;
}
