#include "I2C.h"
#include "Gpio.h"
#include "FreeRTOS.h"
#include "queue.h"

I2C *I2C::instances[1] = { nullptr };

I2C::I2C(uint8_t i2c, uint8_t sda_port, uint8_t sda_pin, uint8_t scl_port, uint8_t scl_pin) {
    uint8_t sda_pin_alt = get_mux_alt(sda_port, sda_pin);
    uint8_t scl_pin_alt = get_mux_alt(scl_port, scl_pin);

    i2c_sda_pin = new Gpio(sda_port, sda_pin, GPIO_DIR_INPUT, sda_pin_alt);
    i2c_scl_pin = new Gpio(scl_port, scl_pin, GPIO_DIR_INPUT, scl_pin_alt);

    i2c_sda_pin->pull(GPIO_PULL_UP);
    i2c_scl_pin->pull(GPIO_PULL_UP);

    switch (i2c) {
        case I2C_LPI2C_0:
            _i2c = LPI2C0;
            break;
        default:
            break;
    }

    // Create FreeRTOS queues for TX and RX buffers
    _tx_buffer = xQueueCreate(320, sizeof(uint16_t));
    _rx_buffer = xQueueCreate(320, sizeof(uint16_t));
}

I2C::~I2C() {
    vQueueDelete(_tx_buffer);
    vQueueDelete(_rx_buffer);
}

void I2C::init(void) {
    i2c_sda_pin->init();
    i2c_scl_pin->init();

    if (_i2c == LPI2C0) {
        MRCC0->MRCC_LPI2C0_CLKSEL = MRCC_MRCC_LPI2C0_CLKSEL_MUX(2);
        MRCC0->MRCC_LPI2C0_CLKDIV = MRCC_MRCC_LPI2C0_CLKDIV_HALT(0) | MRCC_MRCC_LPI2C0_CLKDIV_DIV(0);
        MRCC0->MRCC_GLB_CC0_SET = MRCC_MRCC_GLB_CC0_LPI2C0(1);
        MRCC0->MRCC_GLB_RST0_SET = MRCC_MRCC_GLB_RST0_LPI2C0(1);

        LPI2C0->MCFGR1 = LPI2C_MCFGR1_PRESCALE(0);
        LPI2C0->MCFGR2 = LPI2C_MCFGR2_FILTSDA(1) | LPI2C_MCFGR2_FILTSCL(1);
        LPI2C0->MCCR0 = LPI2C_MCCR0_DATAVD(0x0F) | LPI2C_MCCR0_SETHOLD(0x1D) |
                        LPI2C_MCCR0_CLKHI(0x35) | LPI2C_MCCR0_CLKLO(0x3E);

        LPI2C0->MCFGR1 |= LPI2C_MCFGR1_AUTOSTOP(1);
        LPI2C0->MIER |= LPI2C_MIER_RDIE(1);

        NVIC_SetPriority(LPI2C0_IRQn, 3);
        NVIC_ClearPendingIRQ(LPI2C0_IRQn);
        NVIC_EnableIRQ(LPI2C0_IRQn);

        I2C::instances[0] = this;
        __enable_irq();

        wait_busy();
        LPI2C0->MCR |= LPI2C_MCR_MEN(1);
    }
}

void I2C::beginTransmission(uint8_t address) {
	_lastAddress = address;
    wait_busy();
    _i2c->MSR = 0xFFFFFFFF;
    _i2c->MCR |= LPI2C_MCR_RTF(1) | LPI2C_MCR_RRF(1);
    putword(LPI2C_MTDR_CMD(0b100) | (address << 1));
}

void I2C::endTransmission(void) {
    putword(LPI2C_MTDR_CMD(0b010));

    // Now enable the interrupt to start sending data
    _i2c->MIER |= LPI2C_MIER_TDIE(1);
}

void I2C::endTransmission(bool sendStop) {
    if (sendStop) {
        endTransmission();  // Normal STOP condition
    } else {
    	//do nothing
    }
}

void I2C::write(uint8_t value) {
    putword(LPI2C_MTDR_CMD(0b000) | value);
}

void I2C::write(uint8_t *data, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        putword(LPI2C_MTDR_CMD(0b000) | (data[i]));
    }
}

void I2C::requestFrom(uint8_t address, uint8_t count) {
    putword(LPI2C_MTDR_CMD(0b100) | LPI2C_MTDR_DATA(address << 1) | 1);
    putword(LPI2C_MTDR_CMD(0b001) | LPI2C_MTDR_DATA(count - 1));

    // Enable the interrupt to initiate the read operation
    _i2c->MIER |= LPI2C_MIER_TDIE(1);
}

size_t I2C::available(void) {
    return uxQueueMessagesWaiting(_rx_buffer);
}

void I2C::clearRxBuffer() {
    xQueueReset(_rx_buffer);
}

void I2C::read(uint8_t *data, uint8_t *count) {
    uint8_t max = *count;
    uint16_t c;
    *count = 0;
    while (*count < max && uxQueueMessagesWaiting(_rx_buffer) > 0) {
        if (xQueueReceive(_rx_buffer, &c, portMAX_DELAY) == pdPASS) {
            *data = c;
            data++;
            (*count)++;
        }
    }
}

void I2C::i2c_irq_handler(void) {
    uint16_t c;

    NVIC_ClearPendingIRQ(LPI2C0_IRQn);

    if ((_i2c->MSR & LPI2C_MSR_TDF_MASK) != 0) {
        while (uxQueueMessagesWaiting(_tx_buffer) > 0 && !txfifo_full()) {
            xQueueReceive(_tx_buffer, &c, 0);
            _i2c->MTDR = c;
        }

        if (uxQueueMessagesWaiting(_tx_buffer) == 0) {
            _i2c->MIER &= ~LPI2C_MIER_TDIE(1);
        }
    }

    if ((_i2c->MSR & LPI2C_MSR_RDF_MASK) != 0) {
        c = (uint8_t)(_i2c->MRDR);
        if (xQueueSendFromISR(_rx_buffer, &c, NULL) != pdPASS) {
            while (1) {}
        }
    }
}

gpio_mux_alt I2C::get_mux_alt(int port, int pin) {
    gpio_mux_alt mux_alt = GPIO_MUX_ALT_0;

    switch (port) {
        case 0:
            if (pin == 16 || pin == 17) mux_alt = GPIO_MUX_ALT_2;
            break;
        case 1:
            if (pin == 0 || pin == 1 || pin == 8 || pin == 9 || pin == 30 || pin == 31)
                mux_alt = GPIO_MUX_ALT_3;
            break;
        case 3:
            if (pin == 27 || pin == 28) mux_alt = GPIO_MUX_ALT_2;
            break;
    }

    return mux_alt;
}

void I2C::wait_busy(void) {
    while ((_i2c->MSR & (LPI2C_MSR_BBF_MASK | LPI2C_MSR_MBF_MASK)) != 0) {}
}

extern "C" void LPI2C0_IRQHandler(void) {
    NVIC_ClearPendingIRQ(LPI2C0_IRQn);
    if (I2C::instances[0]) {
        I2C::instances[0]->i2c_irq_handler();
    }
}

void I2C::putword(const uint16_t data) {
    while (xQueueSend(_tx_buffer, &data, portMAX_DELAY) != pdPASS) {}
//    _i2c->MIER |= LPI2C_MIER_TDIE(1);
}

uint16_t I2C::getword(void) {
    uint16_t c = 0;
    while (xQueueReceive(_rx_buffer, &c, portMAX_DELAY) != pdPASS) {}
    return c;
}

bool I2C::txfifo_full(void) {
    uint32_t n = (_i2c->MFSR & LPI2C_MFSR_TXCOUNT_MASK) >> LPI2C_MFSR_TXCOUNT_SHIFT;
    return n == 4;
}

bool I2C::rxfifo_empty(void) {
    return uxQueueMessagesWaiting(_rx_buffer) == 0;
}
