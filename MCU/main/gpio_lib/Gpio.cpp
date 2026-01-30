/*
 * Gpio.cpp
 *
 *  Created on: 13 sep. 2024
 *      Author: thoma
 */

#include <Gpio.h>

#define MAX_PINS 32
static Gpio* gpioInstances[4][MAX_PINS] = { nullptr };  // Voor GPIO poorten 0 t/m 3

Gpio::Gpio() {
	// TODO Auto-generated constructor stub
}

Gpio::Gpio(uint8_t port, uint8_t pin, uint8_t direction, uint8_t mux_alt) {
	_port = port;
	_pin = pin;
	_direction = direction;
	_mux_alt = mux_alt;
}

Gpio::Gpio(uint8_t port, uint8_t pin, uint8_t direction) {
	_port = port;
	_pin = pin;
	_direction = direction;
}

Gpio::Gpio(uint8_t port, uint8_t pin, uint8_t direction, uint8_t invert,
		uint8_t pull) {
	_port = port;
	_pin = pin;
	_direction = direction;
	_invert = invert;
	_pull = pull;
}

Gpio::~Gpio() {
    detachInterrupt();
}

// General functions
// General functions
void Gpio::init() {
	if (_port == GPIO_PORT_UNDEF || _pin == GPIO_PIN_UNDEF
			|| _direction == GPIO_DIR_UNDEF) {
		return;
	}

	switch (_port) {
	case GPIO_PORT_0:
		MRCC0->MRCC_GLB_CC1 |= MRCC_MRCC_GLB_CC1_GPIO0(1);
		MRCC0->MRCC_GLB_CC0 |= MRCC_MRCC_GLB_CC0_PORT0(1);
		MRCC0->MRCC_GLB_RST1 |= MRCC_MRCC_GLB_RST1_GPIO0(1);
		MRCC0->MRCC_GLB_RST0 |= MRCC_MRCC_GLB_RST0_PORT0(1);
		_pin_port = PORT0;
		_pin_gpio = GPIO0;
		break;
	case GPIO_PORT_1:
		MRCC0->MRCC_GLB_CC1 |= MRCC_MRCC_GLB_CC1_GPIO1(1);
		MRCC0->MRCC_GLB_CC0 |= MRCC_MRCC_GLB_CC0_PORT1(1);
		MRCC0->MRCC_GLB_RST1 |= MRCC_MRCC_GLB_RST1_GPIO1(1);
		MRCC0->MRCC_GLB_RST0 |= MRCC_MRCC_GLB_RST0_PORT1(1);
		_pin_port = PORT1;
		_pin_gpio = GPIO1;
		break;
	case GPIO_PORT_2:
		MRCC0->MRCC_GLB_CC1 |= MRCC_MRCC_GLB_CC1_GPIO2(1);
		MRCC0->MRCC_GLB_CC0 |= MRCC_MRCC_GLB_CC0_PORT2(1);
		MRCC0->MRCC_GLB_RST1 |= MRCC_MRCC_GLB_RST1_GPIO2(1);
		MRCC0->MRCC_GLB_RST0 |= MRCC_MRCC_GLB_RST0_PORT2(1);
		_pin_port = PORT2;
		_pin_gpio = GPIO2;
		break;
	case GPIO_PORT_3:
		MRCC0->MRCC_GLB_CC1 |= MRCC_MRCC_GLB_CC1_GPIO3(1);
		MRCC0->MRCC_GLB_CC1 |= MRCC_MRCC_GLB_CC1_PORT3(1);
		MRCC0->MRCC_GLB_RST1 |= MRCC_MRCC_GLB_RST1_GPIO3(1);
		MRCC0->MRCC_GLB_RST1 |= MRCC_MRCC_GLB_RST1_PORT3(1);
		_pin_port = PORT3;
		_pin_gpio = GPIO3;
		break;
	default:
		return;  // Invalid port, should never happen with valid inputs
	}

	// Configure the pin direction
	if (_direction == GPIO_DIR_OUTPUT) {
		_pin_gpio->PDDR |= (1 << _pin);   // Set pin as output
	} else if (_direction == GPIO_DIR_INPUT) {
		_pin_gpio->PDDR &= ~(1 << _pin);  // Set pin as input
	}

	// Initialize PCR register and set the pin multiplexer (e.g., GPIO function)
	uint32_t pcr_register = PORT_PCR_MUX(_mux_alt); // Configure default MUX setting

	// Configure input-specific settings
	if (_direction == GPIO_DIR_INPUT) {
		pcr_register |= PORT_PCR_IBE(1);  // Enable input buffer

		// Inversion logic (invert signal if needed)
		if (_invert == GPIO_INVERT) {
			pcr_register |= PORT_PCR_INV(1);  // Invert input signal
		}
	}

	// Configure pull-up/pull-down resistors
	if (_pull != GPIO_PULL_UNDEF) {
		if (_pull == GPIO_PULL_DISABLE) {
			pcr_register &= ~PORT_PCR_PE(1);  // Disable pull resistors
		} else {
			pcr_register |= PORT_PCR_PE(1);   // Enable pull resistors

			// Set pull-up or pull-down based on the pull type
			if (_pull == GPIO_PULL_DOWN) {
				pcr_register &= ~PORT_PCR_PS(1);  // Configure pull-down
			} else if (_pull == GPIO_PULL_UP) {
				pcr_register |= PORT_PCR_PS(1);   // Configure pull-up
			}
		}
	}

	// Apply the PCR configuration (assuming a register exists for this)
	_pin_port->PCR[_pin] = pcr_register;
}

void Gpio::set_port(gpio_port port) {
	_port = port;
}
void Gpio::set_pin(gpio_pin pin) {
	_pin = pin;
}
void Gpio::set_dir(gpio_direction direction) {
	_direction = direction;
}

// Input functions
uint8_t Gpio::read() {
	if (_pin_gpio->PDIR & (1 << _pin)) {
		return 1;
	} else {
		return 0;
	}
}

void Gpio::write(uint8_t value) {
	if (value) {
		set();
	} else {
		reset();
	}
}
void Gpio::set() {
	_pin_gpio->PSOR |= (1 << _pin);
}
void Gpio::reset() {
	_pin_gpio->PCOR |= (1 << _pin);
}
void Gpio::toggle() {
	_pin_gpio->PTOR |= (1 << _pin);
}

void Gpio::pull(uint8_t pull_dir) {
	_pull = pull_dir;
}

void Gpio::attachInterrupt(GpioCallback callback, uint8_t irqMode) {
    _callback = callback;
    _interruptEnabled = true;
    gpioInstances[_port][_pin] = this;

    // Stel interrupt in via ICR-register
    _pin_gpio->ICR[_pin] = GPIO_ICR_ISF(1) | GPIO_ICR_IRQC(irqMode);

    // Clear bestaande interrupt flag
    _pin_gpio->ISFR[0] = (1 << _pin);

    // NVIC inschakelen voor bijbehorende GPIO poort
    switch (_port) {
        case 0:
            NVIC_SetPriority(GPIO0_IRQn, 3);
            NVIC_EnableIRQ(GPIO0_IRQn);
            break;
        case 1:
            NVIC_SetPriority(GPIO1_IRQn, 3);
            NVIC_EnableIRQ(GPIO1_IRQn);
            break;
        case 2:
            NVIC_SetPriority(GPIO2_IRQn, 3);
            NVIC_EnableIRQ(GPIO2_IRQn);
            break;
        case 3:
            NVIC_SetPriority(GPIO3_IRQn, 3);
            NVIC_EnableIRQ(GPIO3_IRQn);
            break;
    }

    __enable_irq();  // Globaal inschakelen van interrupts
}

void Gpio::detachInterrupt() {
    _callback = nullptr;
    _interruptEnabled = false;
    gpioInstances[_port][_pin] = nullptr;

    // Schakel interrupt uit
    _pin_gpio->ICR[_pin] = GPIO_ICR_ISF(1) | GPIO_ICR_IRQC(0);  // IRQC = 0000b → disabled
}

void Gpio::handleInterrupt() {
    if (_interruptEnabled && _callback) {
        _callback();
    }
    // Clear de interrupt flag
    _pin_gpio->ISFR[0] = (1 << _pin);
}

extern "C" void GPIO0_IRQHandler(void) {
    uint32_t flags = GPIO0->ISFR[0];

    for (uint8_t pin = 0; pin < MAX_PINS; ++pin) {
        if (flags & (1 << pin)) {
            if (gpioInstances[GPIO_PORT_0][pin]) {
                gpioInstances[GPIO_PORT_0][pin]->handleInterrupt();
            }
            GPIO0->ISFR[0] = (1 << pin); // Clear flag
        }
    }

    NVIC_ClearPendingIRQ(GPIO0_IRQn);
}

extern "C" void GPIO1_IRQHandler(void) {
    uint32_t flags = GPIO1->ISFR[0];

    for (uint8_t pin = 0; pin < MAX_PINS; ++pin) {
        if (flags & (1 << pin)) {
            if (gpioInstances[GPIO_PORT_1][pin]) {
                gpioInstances[GPIO_PORT_1][pin]->handleInterrupt();
            }
            GPIO1->ISFR[0] = (1 << pin); // Clear flag
        }
    }

    NVIC_ClearPendingIRQ(GPIO1_IRQn);
}

extern "C" void GPIO2_IRQHandler(void) {
    uint32_t flags = GPIO2->ISFR[0];

    for (uint8_t pin = 0; pin < MAX_PINS; ++pin) {
        if (flags & (1 << pin)) {
            if (gpioInstances[GPIO_PORT_2][pin]) {
                gpioInstances[GPIO_PORT_2][pin]->handleInterrupt();
            }
            GPIO2->ISFR[0] = (1 << pin); // Clear flag
        }
    }

    NVIC_ClearPendingIRQ(GPIO2_IRQn);
}

extern "C" void GPIO3_IRQHandler(void) {
    uint32_t flags = GPIO3->ISFR[0];

    for (uint8_t pin = 0; pin < MAX_PINS; ++pin) {
        if (flags & (1 << pin)) {
            if (gpioInstances[GPIO_PORT_3][pin]) {
                gpioInstances[GPIO_PORT_3][pin]->handleInterrupt();
            }
            GPIO3->ISFR[0] = (1 << pin); // Clear flag
        }
    }

    NVIC_ClearPendingIRQ(GPIO3_IRQn);
}

