/*
 * PID.h
 *
 *  Created on: 4 dec. 2024
 *      Author: trist
 */

#ifndef PID_H_
#define PID_H_

    // Kp -  proportional gain
    // Ki -  Integral gain
    // Kd -  derivative gain
    // dt -  loop interval time
    // max - maximum value of manipulated variable
    // min - minimum value of manipulated variable'

using namespace std;

class PID {
public:
    PID( float inMin, float inMax, float outMin, float outMax, float Kp, float Ki, float Kd );
	~PID();

    void changeKp(float Kp){_Kp = Kp;}
    void changeKd(float Kd){_Kd = Kd;}
    void changeKi(float Ki){_Ki = Ki;}
    void updateCoefficients(float Kp, float Ki, float Kd);

    // Returns the manipulated variable given a setpoint and current process value
    float calculate( float setpoint, float xValue, float dt );


private:

    float map(float x, float in_min, float in_max, float out_min, float out_max);

    float _inMin;
    float _inMax;
    float _outMin;
    float _outMax;

    float _mapValue = 100;

    float _Kp;
    float _Ki;
    float _Kd;
    float _pre_error;
    float _integral;
    float _mappingVal;

    float Pout = 0;
    float Iout = 0;
    float Dout = 0;
    float derivative = 0;
};

#endif /* PID_H_ */
