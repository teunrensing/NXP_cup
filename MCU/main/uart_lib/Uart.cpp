/*
 * Uart.cpp
 *
 * Created on: 10 okt. 2024
 * Author: thoma
 */

#include "Uart.h"

// Initialize static instance array
Uart *Uart::instances[3] = { nullptr, nullptr, nullptr };

Uart::Uart(uint8_t uart, uint8_t rx_port, uint8_t rx_pin, uint8_t tx_port,
		uint8_t tx_pin) {

	uint8_t rx_pin_alt = get_mux_alt(rx_port, rx_pin);
	uint8_t tx_pin_alt = get_mux_alt(tx_port, tx_pin);

	uart_rx_pin = new Gpio(rx_port, rx_pin, GPIO_DIR_INPUT, rx_pin_alt);
	uart_tx_pin = new Gpio(tx_port, tx_pin, GPIO_DIR_OUTPUT, tx_pin_alt);

	switch (uart) {
	case UART_LPUART_0:
		_uart = LPUART0;
		break;
	case UART_LPUART_1:
		_uart = LPUART1;
		break;
	case UART_LPUART_2:
		_uart = LPUART2;
		break;
	default:
		break;
	}
}

Uart::~Uart() {
    // Ideally delete gpio pointers here to prevent memory leaks if Uart is destroyed
    delete uart_rx_pin;
    delete uart_tx_pin;
}

void Uart::init(const uint32_t baud) {
	_baud = baud;

	uart_rx_pin->init();
	uart_tx_pin->init();

	if (_uart == LPUART0) {
		MRCC0->MRCC_LPUART0_CLKSEL = MRCC_MRCC_LPUART0_CLKSEL_MUX(0b010);
		MRCC0->MRCC_LPUART0_CLKDIV = 0;
		MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_LPUART0(1);
		MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_LPUART0(1);
	} else if (_uart == LPUART1) {
		MRCC0->MRCC_LPUART1_CLKSEL = MRCC_MRCC_LPUART1_CLKSEL_MUX(0b010);
		MRCC0->MRCC_LPUART1_CLKDIV = 0;
		MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_LPUART1(1);
		MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_LPUART1(1);
	} else if (_uart == LPUART2) {
		MRCC0->MRCC_LPUART2_CLKSEL = MRCC_MRCC_LPUART0_CLKSEL_MUX(0b010);
		MRCC0->MRCC_LPUART2_CLKDIV = 0;
		MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_LPUART2(1);
		MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_LPUART2(1);
	}

	// Configure baud rate
	_uart->BAUD = LPUART_BAUD_OSR(0b01111) | LPUART_BAUD_SBR(CLK_FRO_48MHZ / (baud * 16));

	// Enable transmitter, receiver, and receiver interrupt
	_uart->CTRL |= LPUART_CTRL_TE(1) | LPUART_CTRL_RIE(1) | LPUART_CTRL_RE(1);

	// Setup NVIC
	IRQn_Type irq = LPUART0_IRQn; // Default
	if (_uart == LPUART0) { irq = LPUART0_IRQn; Uart::instances[0] = this; }
	else if (_uart == LPUART1) { irq = LPUART1_IRQn; Uart::instances[1] = this; }
	else if (_uart == LPUART2) { irq = LPUART2_IRQn; Uart::instances[2] = this; }

	NVIC_SetPriority(irq, 3);
	NVIC_ClearPendingIRQ(irq);
	NVIC_EnableIRQ(irq);

	__enable_irq();
}

// Renamed argument to uint8_t for consistency
void Uart::putchar(const uint8_t data) {
	// Wait for space in the buffer, then add the data
	while (!_tx_buffer.push(data)) {
		// NOTE: This blocks if buffer is full.
	}

	// Enable Transmit Data Register Empty (TDRE) interrupt
	_uart->CTRL |= LPUART_CTRL_TIE(1);
}

// Added this function to match the Logic Code requirements
void Uart::writechar(const uint8_t data) {
	putchar(data);
}

uint8_t Uart::readchar(void) {
	uint8_t data = 0;

	// Wait for data in the receive buffer
	// WARNING: This blocks if buffer is empty.
	// Always check available() before calling this in the Task.
	while (!_rx_buffer.pop(&data)) {
	}

	return data;
}

bool Uart::available(void){
	return !_rx_buffer.isEmpty();
}

void Uart::setReceiveCallback(void (*callback)(void*), void* context) {
    receiveCallback = callback;
    callbackContext = context;
}

// Interrupt handler function
void Uart::uart_irq_handler() {
	uint8_t c;

	// Data transmitted?
	if (_uart->STAT & LPUART_STAT_TDRE_MASK) {
		if (_tx_buffer.pop(&c)) {
			_uart->DATA = c;
		} else {
			// Disable TDRE interrupt if buffer empty
			_uart->CTRL &= ~(LPUART_CTRL_TIE(1));
		}
	}

	// Data received?
	if (_uart->STAT & LPUART_STAT_RDRF_MASK) {
		c = (uint8_t) (_uart->DATA);
		if (!_rx_buffer.push(c)) {
			// Buffer overflow error handling
		}
		// Notify application via callback
		if (receiveCallback) {
			receiveCallback(callbackContext);
		}
	}
}

gpio_mux_alt Uart::get_mux_alt(int port, int pin) {

	gpio_mux_alt mux_alt = GPIO_MUX_ALT_0;

	switch (port) {
	case 0:
		switch (pin) {
		case 2:
			mux_alt = GPIO_MUX_ALT_2;
			break; // Added missing break
		case 3:
			mux_alt = GPIO_MUX_ALT_2;
			break;
		default:
			break;
		}
		break;
	case 1:
		switch (pin) {
		case 4:
			mux_alt = GPIO_MUX_ALT_3;
			break; // Added missing break
		case 5:
			mux_alt = GPIO_MUX_ALT_3;
			break;
		case 8:
			mux_alt = GPIO_MUX_ALT_2;
			break; // Added missing break
		case 9:
			mux_alt = GPIO_MUX_ALT_2;
			break;
		case 12:
			mux_alt = GPIO_MUX_ALT_3;
			break; // Added missing break
		case 13:
			mux_alt = GPIO_MUX_ALT_3;
			break;
		default:
			break;
		}
		break;
	case 2:
		switch (pin) {
		case 0:
			mux_alt = GPIO_MUX_ALT_2;
			break; // Added missing break
		case 1:
			mux_alt = GPIO_MUX_ALT_2;
			break;
		case 2:
			mux_alt = GPIO_MUX_ALT_3;
			break; // Added missing break
		case 3:
			mux_alt = GPIO_MUX_ALT_3;
			break;
		case 12:
			mux_alt = GPIO_MUX_ALT_3;
			break; // Added missing break
		case 13:
			mux_alt = GPIO_MUX_ALT_3;
			break;
		default:
			break;
		}
		break;
	case 3:
		switch (pin) {
		case 8:
			mux_alt = GPIO_MUX_ALT_3;
			break; // Added missing break
		case 9:
			mux_alt = GPIO_MUX_ALT_3;
			break;
		case 14:
			mux_alt = GPIO_MUX_ALT_2;
			break; // Added missing break
		case 15:
			mux_alt = GPIO_MUX_ALT_2;
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
	return mux_alt;
}

extern "C" void LPUART0_IRQHandler(void) {
	NVIC_ClearPendingIRQ(LPUART0_IRQn);
	if (Uart::instances[0]) {
		Uart::instances[0]->uart_irq_handler();
	}
}

extern "C" void LPUART1_IRQHandler(void) {
	NVIC_ClearPendingIRQ(LPUART1_IRQn);
	if (Uart::instances[1]) {
		Uart::instances[1]->uart_irq_handler();
	}
}

extern "C" void LPUART2_IRQHandler(void) {
	NVIC_ClearPendingIRQ(LPUART2_IRQn);
	if (Uart::instances[2]) {
		Uart::instances[2]->uart_irq_handler();
	}
}
