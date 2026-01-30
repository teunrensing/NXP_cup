/*
 * Uart.h
 *
 *  Created on: 10 okt. 2024
 *      Author: thoma
 */

#ifndef UART_H_
#define UART_H_

//standard libraries
#include <stdint.h>

//MCXA153 chip library
#include <MCXA153.h>

//custom libs
#include <CircularBuffer.h>
#include <Gpio.h>


enum uart_module {
	UART_LPUART_0, UART_LPUART_1, UART_LPUART_2, UART_UNDEF,
};

class Uart {
public:
	Uart(uint8_t uart, uint8_t rx_port, uint8_t rx_pin, uint8_t tx_port,
			uint8_t tx_pin);
	virtual ~Uart();

	void init(const uint32_t baud);
	void putchar(const uint8_t data);
	void writechar(const uint8_t data); // Add this line
	uint8_t readchar(void);
	bool available(void);


	// Callback setter for data-ready notification
	void setReceiveCallback(void (*callback)(void*), void* context);

	// Map the interrupt handler
	static Uart *instances[3];

	void uart_irq_handler(void);

private:


	gpio_mux_alt get_mux_alt(int port, int pin);

	uint32_t _baud;
	LPUART_Type *_uart;

	Gpio *uart_rx_pin;
	Gpio *uart_tx_pin;

	CircularBuffer<uint8_t, 128> _tx_buffer;
	CircularBuffer<uint8_t, 128> _rx_buffer;

	// Callback for data received
	void (*receiveCallback)(void*) = nullptr;
	void* callbackContext = nullptr;

};

#endif /* UART_H_ */
