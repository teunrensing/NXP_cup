/*
 * DeltaTimer.cpp
 * Optimized for MCXA153
 */


#include "DeltaTimer.h"


DeltaTimer::DeltaTimer() {
    prevTimer = 0;
}

DeltaTimer::~DeltaTimer() {
}

void DeltaTimer::init(){
    // 1. Clock Gate: Ensure internal reference is selectable
    // Warning: Verify '0b101' maps to a valid 1MHz or similar clock in your datasheet
    MRCC0->MRCC_LPTMR0_CLKSEL = MRCC_MRCC_LPTMR0_CLKSEL_MUX(0b101);
    MRCC0->MRCC_LPTMR0_CLKDIV = 0;

    // 2. Configure: Free Running Mode (TFC=1)
    LPTMR0->CSR = LPTMR_CSR_TFC(1);

    // 3. Prescaler: Bypass (PBYP=1), Clock Source (PCS=11 or similar)
    // Double check PSR logic against your specific clock speed requirements
    LPTMR0->PSR |= LPTMR_PSR_PBYP(1) | LPTMR_PSR_PCS(0b11);

    // 4. Compare Register: Set to Max for free-running wrap-around
    // Assuming timerSize is defined in header (e.g., 0xFFFF or 0xFFFFFFFF)
    LPTMR0->CMR = timerSize;

    // 5. Enable
    LPTMR0->CSR |= LPTMR_CSR_TEN(1);
}

uint32_t DeltaTimer::getAndResetDeltaT(){
    // 1. Latch current value (Writing to CNR latches the count on some NXP chips)
    LPTMR0->CNR = 0;

    // 2. Read Latched Value
    uint32_t currentTimer = LPTMR0->CNR;
    uint32_t deltaT = 0;

    // 3. Calculate Delta (Integer Math)
    if(prevTimer <= currentTimer){
        deltaT = currentTimer - prevTimer;
    } else {
        // Handle Wrap-Around
        deltaT = (timerSize - prevTimer) + currentTimer + 1;
    }

    // 4. Update State
    prevTimer = currentTimer;

    return deltaT;
}

uint32_t DeltaTimer::getDeltaT(){
    LPTMR0->CNR = 0; // Latch
    uint32_t currentTimer = LPTMR0->CNR;

    if(prevTimer <= currentTimer){
        return currentTimer - prevTimer;
    } else {
        return (timerSize - prevTimer) + currentTimer + 1;
    }
}

void DeltaTimer::resetDeltaT(){
    LPTMR0->CNR = 0; // Latch
    prevTimer = LPTMR0->CNR;
}

uint32_t DeltaTimer::getMHzTmrVal(){
    LPTMR0->CNR = 0; // Latch
    return LPTMR0->CNR;
}
