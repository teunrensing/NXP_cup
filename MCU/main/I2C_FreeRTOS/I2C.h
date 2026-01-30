#ifndef I2C_H_
#define I2C_H_

// Standard libraries
#include <stdint.h>

// MCXA153 chip library
#include <MCXA153.h>

// FreeRTOS libraries
#include "FreeRTOS.h"
#include "queue.h"

// Custom libs
#include "Gpio.h"

enum i2c_module {
	I2C_LPI2C_0, I2C_UNDEF,
};

class I2C {
public:
	I2C(uint8_t i2c, uint8_t sda_port, uint8_t sda_pin, uint8_t scl_port, uint8_t scl_pin);
	virtual ~I2C();

	void init(void);

	void beginTransmission(uint8_t address);
	void endTransmission(void);
	void endTransmission(bool sendStop);
	void write(uint8_t value);
	void write(uint8_t *data, uint32_t count);
	void requestFrom(uint8_t address, uint8_t count);
	size_t available();
	void clearRxBuffer();
	void read(uint8_t *data, uint8_t *count);

	// Map the interrupt handler
	static I2C *instances[1];

	void i2c_irq_handler(void);

private:
	gpio_mux_alt get_mux_alt(int port, int pin);

	void wait_busy(void);
	void putword(const uint16_t data);
	uint16_t getword(void);

	bool txfifo_full(void);
	bool rxfifo_empty(void);

	LPI2C_Type *_i2c;

	Gpio *i2c_sda_pin;
	Gpio *i2c_scl_pin;

	QueueHandle_t _tx_buffer;
	QueueHandle_t _rx_buffer;

	uint8_t _lastAddress;
};

#endif /* I2C_H_ */
