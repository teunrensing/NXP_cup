/*
 * CtimerServo.h
 *
 *  Created on: 16 okt. 2024
 *      Author: thoma
 */

#ifndef CTIMERSERVO_H_
#define CTIMERSERVO_H_

//standard libraries
#include <stdint.h>

//MCXA153 chip library
#include <MCXA153.h>

//custom libs
#include <Gpio.h>

enum counter_module {
	COUNTER_CTIMER_0, COUNTER_CTIMER_1, COUNTER_CTIMER_2, COUNTER_UNDEF
};

enum counter_match {
	COUNTER_MATCH_0,
	COUNTER_MATCH_1,
	COUNTER_MATCH_2,
	COUNTER_MATCH_3,
	COUNTER_MATCH_UNDEF,
};

class CtimerServo {
public:
	CtimerServo(uint8_t counter, uint8_t port, uint8_t pin);
	virtual ~CtimerServo();
	void init();

	void setDutyCycle(uint32_t value);

private:

	uint8_t get_mux_alt(int port, int pin);
	uint8_t get_match(int port, int pin);

	CTIMER_Type *ctimer;
	Gpio *pwm_pin;

	uint8_t _counter_match = COUNTER_MATCH_UNDEF;

};

#endif /* CTIMERSERVO_H_ */
