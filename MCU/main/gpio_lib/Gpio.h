/*
 * gpio.h
 *
 *  Created on: 13 sep. 2024
 *      Author: thoma
 */

#ifndef GPIO_H_
#define GPIO_H_

//standard libraries
#include <stdint.h>

//MCXA153 chip library
#include <MCXA153.h>

enum gpio_port {
	GPIO_PORT_0, GPIO_PORT_1, GPIO_PORT_2, GPIO_PORT_3, GPIO_PORT_UNDEF
};

enum gpio_pin {
	GPIO_PIN_0,
	GPIO_PIN_1,
	GPIO_PIN_2,
	GPIO_PIN_3,
	GPIO_PIN_4,
	GPIO_PIN_5,
	GPIO_PIN_6,
	GPIO_PIN_7,
	GPIO_PIN_8,
	GPIO_PIN_9,
	GPIO_PIN_10,
	GPIO_PIN_11,
	GPIO_PIN_12,
	GPIO_PIN_13,
	GPIO_PIN_14,
	GPIO_PIN_15,
	GPIO_PIN_16,
	GPIO_PIN_17,
	GPIO_PIN_18,
	GPIO_PIN_19,
	GPIO_PIN_20,
	GPIO_PIN_21,
	GPIO_PIN_22,
	GPIO_PIN_23,
	GPIO_PIN_24,
	GPIO_PIN_25,
	GPIO_PIN_26,
	GPIO_PIN_27,
	GPIO_PIN_28,
	GPIO_PIN_29,
	GPIO_PIN_30,
	GPIO_PIN_31,
	GPIO_PIN_UNDEF
};

enum gpio_direction {
	GPIO_DIR_INPUT, GPIO_DIR_OUTPUT, GPIO_DIR_UNDEF
};

enum gpio_mux_alt {
	GPIO_MUX_ALT_0,
	GPIO_MUX_ALT_1,
	GPIO_MUX_ALT_2,
	GPIO_MUX_ALT_3,
	GPIO_MUX_ALT_4,
	GPIO_MUX_ALT_5,
	GPIO_MUX_ALT_6,
	GPIO_MUX_ALT_7,
	GPIO_MUX_ALT_8,
	GPIO_MUX_ALT_9,
	GPIO_MUX_ALT_10,
	GPIO_MUX_ALT_11,
	GPIO_MUX_ALT_12,
	GPIO_MUX_ALT_13,
};

enum gpio_pull {
	GPIO_PULL_DISABLE, GPIO_PULL_UP, GPIO_PULL_DOWN, GPIO_PULL_UNDEF
};

enum gpio_invert {
	GPIO_NORMAL, GPIO_INVERT, GPIO_INVERT_UNDEF
};

typedef void (*GpioCallback)();

class Gpio {
public:
	Gpio();
	Gpio(uint8_t port, uint8_t pin, uint8_t direction, uint8_t mux_alt);
	Gpio(uint8_t port, uint8_t pin, uint8_t direction);
	Gpio(uint8_t port, uint8_t pin, uint8_t direction, uint8_t invert,
			uint8_t pull);
	virtual ~Gpio();

	//general functions
	void init();
	void set_port(gpio_port port);
	void set_pin(gpio_pin pin);
	void set_dir(gpio_direction direction);
	void invert(gpio_invert invert);

	//input functions
	uint8_t read();
	void pull(uint8_t pull_dir);

	//output functions
	void write(uint8_t value);
	void set();
	void reset();
	void toggle();

    // Interrupt functionaliteit
    void attachInterrupt(GpioCallback callback, uint8_t irqMode);
    void detachInterrupt();
    void handleInterrupt();

private:
	uint8_t _port = GPIO_PORT_UNDEF;
	uint8_t _pin = GPIO_PIN_UNDEF;
	uint8_t _direction = GPIO_DIR_UNDEF;
	uint8_t _mux_alt = GPIO_MUX_ALT_0; //GPIO MUX ALT 0 is GPIO

	uint8_t _invert = GPIO_INVERT_UNDEF;
	uint8_t _pull = GPIO_PULL_UNDEF;

	PORT_Type *_pin_port;
	GPIO_Type *_pin_gpio;

    GpioCallback _callback = nullptr;
    bool _interruptEnabled = false;

};

#endif /* GPIO_H_ */
