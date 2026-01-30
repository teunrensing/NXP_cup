/*
 * PID.cpp
 *
 *  Created on: 4 dec. 2024
 *      Author: trist
 */

//#include <iostream>
#include <cmath>
#include "Pid.h"

using namespace std;

PID::PID(float inMin, float inMax, float outMin, float outMax, float Kp, float Ki, float Kd):
    		_inMin(inMin),
    	    _inMax(inMax),
			_outMin(outMin),
			_outMax(outMax),
    	    _Kp(Kp),
    	    _Ki(Ki),
    	    _Kd(Kd),
    	    _pre_error(0),
    	    _integral(0)
{
	_mappingVal = (outMin + outMax) / 2;
}

void PID::updateCoefficients(float Kp, float Ki, float Kd) {
    _Kp = Kp;
    _Ki = Ki;
    _Kd = Kd;
}

float PID::calculate( float setpoint, float xValue, float dt )
{
	xValue = map(xValue, _inMin, _inMax, -_mapValue, _mapValue);
	setpoint = map (setpoint, _inMin, _inMax, -_mapValue, _mapValue);

    // Calculate error
    float _error = setpoint - xValue;

    // Proportional term
    if(_Kp != 0){
    	Pout = _Kp * _error;
    } else {
    	Pout = 0;
    }

    // Integral term
    if(_Ki != 0){
        _integral += _error * dt;
        Iout = _Ki * _integral;
    } else {
    	Iout = 0;
    }

    // Derivative term
    if(_Kd != 0){
        derivative = (dt == 0) ? 0 : (_error - _pre_error) / dt;
    //    double derivative = (error - _pre_error) / dt;
        Dout = _Kd * derivative;
    } else {
        Dout = 0;
    }

    // Calculate total output
    float output = Pout + Iout + Dout;

    // Restrict to max/min
    if( output > _mapValue )
        output = _mapValue;
    else if( output < -_mapValue )
        output = -_mapValue;

    // Save error to previous error
    _pre_error = _error;

    // Map output
    output = map(output, -_mapValue, _mapValue, _outMin, _outMax);

    return output;
}

float PID::map(float x, float in_min, float in_max, float out_min, float out_max) {
	  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
	}

PID::~PID() {}
