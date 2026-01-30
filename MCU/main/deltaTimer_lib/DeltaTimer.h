/*
 * DeltaTimer.h
 *
 *  Created on: 10 dec. 2024
 *      Author: trist
 */

#ifndef DELTATIMER_H_
#define DELTATIMER_H_

#include <MCXA153.h>
#include <stdbool.h>
	extern volatile bool lptmr0_timeout_flag;

class DeltaTimer {
public:
	DeltaTimer();
	virtual ~DeltaTimer();

	void init();
	uint32_t getAndResetDeltaT();
	uint32_t getDeltaT();
	void resetDeltaT();
	uint32_t getMHzTmrVal();

private:
	uint32_t prevTimer = 0;
	const uint32_t timerSize = 0xffffffff;
};

#endif /* DELTATIMER_H_ */
