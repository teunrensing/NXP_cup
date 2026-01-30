/*
 * CtimerServo.cpp
 *
 *  Created on: 16 okt. 2024
 *      Author: thoma
 */

#include "CtimerServo.h"

CtimerServo::CtimerServo(uint8_t counter, uint8_t port, uint8_t pin) {

	uint8_t pin_alt = get_mux_alt(port, pin);

	pwm_pin = new Gpio(port, pin, GPIO_DIR_OUTPUT, pin_alt);

	_counter_match = get_match(port, pin);

	switch (counter) {
	case COUNTER_CTIMER_0:
		ctimer = CTIMER0;
		break;
	case COUNTER_CTIMER_1:
		ctimer = CTIMER1;
		break;
	case COUNTER_CTIMER_2:
		ctimer = CTIMER2;
		break;
	default:
		break;
	}

}

CtimerServo::~CtimerServo() {
	// TODO Auto-generated destructor stub
}

void CtimerServo::init() {

	if (ctimer == CTIMER0) {
		MRCC0->MRCC_CTIMER0_CLKSEL = MRCC_MRCC_CTIMER0_CLKSEL_MUX(0b101);
		MRCC0->MRCC_CTIMER0_CLKDIV = 0;  // Set clock divider to 1
		SYSCON->CTIMERGLOBALSTARTEN |=
				SYSCON_CTIMERGLOBALSTARTEN_CTIMER0_CLK_EN(1);

		MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_CTIMER0(1);
		MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_CTIMER0(1);

	} else if (ctimer == CTIMER1) {

		MRCC0->MRCC_CTIMER1_CLKSEL = MRCC_MRCC_CTIMER1_CLKSEL_MUX(0b101);
		MRCC0->MRCC_CTIMER1_CLKDIV = 0;  // Set clock divider to 1
		SYSCON->CTIMERGLOBALSTARTEN |=
				SYSCON_CTIMERGLOBALSTARTEN_CTIMER1_CLK_EN(1);

		MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_CTIMER1(1);
		MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_CTIMER1(1);

	} else if (ctimer == CTIMER2) {

		MRCC0->MRCC_CTIMER2_CLKSEL = MRCC_MRCC_CTIMER2_CLKSEL_MUX(0b101);
		MRCC0->MRCC_CTIMER2_CLKDIV = 0;  // Set clock divider to 1
		SYSCON->CTIMERGLOBALSTARTEN |=
				SYSCON_CTIMERGLOBALSTARTEN_CTIMER2_CLK_EN(1);

		MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_CTIMER2(1);
		MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_CTIMER2(1);

	}

	// Set prescaler and match registers
	ctimer->PR = 0;
	ctimer->MR[_counter_match] = 20000 - 1500;
	ctimer->MR[3] = 20000 - 1;

	ctimer->MCR |= CTIMER_MCR_MR3R(1);
	ctimer->PWMC |= (1 << _counter_match) | CTIMER_PWMC_PWMEN3(1); // Enable PWM output

	// Configure the GPIO pin for the correct CTIMER function
	pwm_pin->init();

	ctimer->TCR |= CTIMER_TCR_CEN(1);  // Start the timer

}

void CtimerServo::setDutyCycle(uint32_t value) {
    value = (value < 1000) ? 1000 : value;
    value = (value > 2000) ? 2000 : value;

    if (ctimer) {
        ctimer->MR[_counter_match] = 20000 - value;
    }
}

uint8_t CtimerServo::get_mux_alt(int port, int pin) {

	gpio_mux_alt mux_alt = GPIO_MUX_ALT_0;

	switch (port) {
	case 0:
		switch (pin) {
		case 2:
		case 3:
		case 16:
		case 17:
			mux_alt = GPIO_MUX_ALT_4;
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	case 1:
		switch (pin) {
		case 5:
		case 10:
		case 11:
		case 12:
			mux_alt = GPIO_MUX_ALT_4;
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	case 2:
		switch (pin) {
		case 2:
		case 12:
		case 13:
		case 16:
			mux_alt = GPIO_MUX_ALT_5;
			break;
		case 20:
		case 21:
			mux_alt = GPIO_MUX_ALT_4;
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	case 3:
		switch (pin) {
		case 10:
		case 11:
		case 12:
			mux_alt = GPIO_MUX_ALT_4;
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	default:
		// Handle error or default case if necessary
		break;
	}

	return mux_alt;
}

uint8_t CtimerServo::get_match(int port, int pin) {

	counter_match match_reg = COUNTER_MATCH_UNDEF; // Default value for undefined cases

	switch (port) {
	case 0:
		switch (pin) {
		case 2:
		case 16:
			match_reg = COUNTER_MATCH_0;  // CT0_MAT0
			break;
		case 3:
		case 17:
			match_reg = COUNTER_MATCH_1;  // CT0_MAT1
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	case 1:
		switch (pin) {
		case 5:
			match_reg = COUNTER_MATCH_2;  // CT1_MAT2
			break;
		case 10:
			match_reg = COUNTER_MATCH_0;  // CT2_MAT0
			break;
		case 11:
			match_reg = COUNTER_MATCH_1;  // CT2_MAT1
			break;
		case 12:
			match_reg = COUNTER_MATCH_2;  // CT2_MAT2
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	case 2:
		switch (pin) {
		case 2:
			match_reg = COUNTER_MATCH_2;  // CT2_MAT2
			break;
		case 12:
			match_reg = COUNTER_MATCH_0;  // CT0_MAT0
			break;
		case 13:
			match_reg = COUNTER_MATCH_1;  // CT0_MAT1
			break;
		case 16:
			match_reg = COUNTER_MATCH_2;  // CT0_MAT2
			break;
		case 20:
			match_reg = COUNTER_MATCH_0;  // CT2_MAT0
			break;
		case 21:
			match_reg = COUNTER_MATCH_1;  // CT2_MAT1
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	case 3:
		switch (pin) {
		case 10:
			match_reg = COUNTER_MATCH_0;  // CT1_MAT0
			break;
		case 11:
			match_reg = COUNTER_MATCH_1;  // CT1_MAT1
			break;
		case 12:
			match_reg = COUNTER_MATCH_2;  // CT1_MAT2
			break;
		default:
			// Handle error or default case if necessary
			break;
		}
		break;

	default:
		// Handle error or default case if necessary
		break;
	}

	return match_reg;
}
