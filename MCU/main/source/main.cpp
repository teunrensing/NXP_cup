#include "math.h"
#include <algorithm> // For std::min, std::max

// mcx a libs
#include "MCXA153.h"
#include "fsl_ctimer.h"  // <--- REQUIRED: For CTIMER_Init, CTIMER_SetupCapture
#include "fsl_clock.h"   // <--- REQUIRED: To set CTIMER clocks
#include "fsl_common.h"  // <--- REQUIRED: For standard definitions
#include "pin_mux.h"     // <--- REQUIRED: For pin routing
#include "board.h"       // <--- REQUIRED: For board initialization

// freertos libs
#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "task.h"

// custom libs
#include "Gpio.h"
#include "vl53l1_platform.h"
#include "VL53L1X_api.h"
#include "I2C.h"
#include "Uart.h"
#include "CtimerServo.h"
#include "Pid.h"
#include "DeltaTimer.h"

// =============================================================
// SPEED MEASUREMENT GLOBALS
// =============================================================
volatile uint32_t g_last_pulse_time_us = 0;
volatile uint32_t g_pulse_interval_us = 0;
volatile bool g_first_pulse_received = false;

// Timeout threshold: if no pulse for 500ms, consider speed 0.
const uint32_t SPEED_TIMEOUT_US = 500000;

// =============================================================
// GLOBAL CONFIGURATION & VARIABLES
// =============================================================

// Protocol Constants
#define START_BYTE  0xFF
#define STOP_BYTE   0xFE

#define VISION_BYTE 0x01
#define PID_BYTE    0x02
#define TUNING_BYTE 0x03
#define STATUS_BYTE 0x04

// Wheel / Speed Constants
#define PI 3.1415926f
// Volatile is mandatory because this changes inside an interrupt
volatile uint32_t g_hall_pulse_count = 0;

// Configuration
const float WHEEL_CIRCUMFERENCE_M = 0.052*PI/3.0; // Adjust to your wheel size
// -------------------------------------------------------------
// TUNING VARIABLES (Volatile for shared access)
// -------------------------------------------------------------

volatile float brake_weight = 1.0f;    // Default 1.0
volatile float aim_weight_near = 1.0f; // Stored for protocol consistency
volatile float aim_weight_far = 0.2f;  // Stored for protocol consistency

const uint16_t corner_threshold = 130; // Default threshold for boosting
const float corner_boost = 1.5f;      // Default multiplier for boosting

// -------------------------------------------------------------
// PID & MOTOR GLOBALS
volatile float P = 2.0;
volatile float I = 0.0;
volatile float D = 1.0;
volatile float steeringGamma = 1;
volatile float speedGamma = 1;
volatile uint32_t max_speed = 1550;
volatile uint32_t min_speed = 1550;
volatile int mode = 0;

// Monitoring Globals
volatile float current_speed_m_s = 0.0f;   // Updated to m/s
volatile int32_t current_steering_pwm = 1500;
static volatile uint32_t hall_counter = 0;

// Gpios
Gpio LedR = Gpio(GPIO_PORT_3, GPIO_PIN_12, GPIO_DIR_OUTPUT);
Gpio LedG = Gpio(GPIO_PORT_3, GPIO_PIN_13, GPIO_DIR_OUTPUT);
Gpio LedB = Gpio(GPIO_PORT_3, GPIO_PIN_0, GPIO_DIR_OUTPUT);

Gpio SW2 = Gpio(GPIO_PORT_3, GPIO_PIN_29, GPIO_DIR_INPUT, GPIO_INVERT, GPIO_PULL_UP);
Gpio SW3 = Gpio(GPIO_PORT_1, GPIO_PIN_7, GPIO_DIR_INPUT,  GPIO_INVERT, GPIO_PULL_UP);
Gpio sp_gpio = Gpio(GPIO_PORT_3, GPIO_PIN_28, GPIO_DIR_INPUT);

// UART
Uart uart = Uart(UART_LPUART_1, GPIO_PORT_3, GPIO_PIN_8, GPIO_PORT_3, GPIO_PIN_9);

// Hardware Objects
CtimerServo steeringServo = CtimerServo(COUNTER_CTIMER_1, GPIO_PORT_3, GPIO_PIN_10);
CtimerServo motorServo = CtimerServo(COUNTER_CTIMER_1, GPIO_PORT_3, GPIO_PIN_11);
I2C Wire(I2C_LPI2C_0, GPIO_PORT_1, GPIO_PIN_8, GPIO_PORT_1, GPIO_PIN_9);

// VL53L1X
static const uint16_t dev = 0x52;

// Queues & Handles
typedef struct {
    int16_t X;         // Steering Center (e.g. 0-640)
    int16_t Y;         // Lookahead Height
    uint8_t marker;    // Start/Stop detected
    uint8_t brakeVal;  // NEW: Brake Factor (0-100) from RPi
} track_t;


QueueHandle_t TrackPosQueue;
static TaskHandle_t xTaskToNotify = nullptr;

// This function is called by the NXP driver when the sensor goes HIGH
// =============================================================
// INTERRUPT SERVICE ROUTINE (ISR)
// =============================================================

// Define the IRQ mode for Rising Edge (Standard NXP/Kinetis value is usually 0x09)
#define IRQ_TYPE_RISING_EDGE 0x0A

// =============================================================
// SPEED MEASUREMENT GLOBALS (Tick Based)
// =============================================================
// FreeRTOS ticks are usually 'TickType_t' (uint32_t)
volatile TickType_t g_last_pulse_tick = 0;
volatile TickType_t g_pulse_interval_ticks = 0;

// Timeout: 500ms equivalent in ticks
const TickType_t SPEED_TIMEOUT_TICKS = pdMS_TO_TICKS(500);

void hallSensorCallback() {
    // 1. Get current OS Tick Count (safe inside ISR)
    TickType_t now = xTaskGetTickCountFromISR();

    // 2. Calculate Delta
    if (g_first_pulse_received) {
        TickType_t dt = now - g_last_pulse_tick;

        // Filter noise: Ensure at least 1 tick has passed
        // (If tick rate is 1000Hz, this filters anything faster than 1ms)
        if (dt > 0) {
            g_pulse_interval_ticks = dt;
            g_last_pulse_tick = now;
        }
    } else {
        // First pulse setup
        g_last_pulse_tick = now;
        g_first_pulse_received = true;
    }
}
// =============================================================
// SPEED MEASUREMENT GLOBALS & HELPERS
// =============================================================


// Helper to get current microseconds from CTIMER0


// =============================================================
// UART HELPERS
// =============================================================

void sendByte(uint8_t byte) {
    uart.writechar(byte);
}

void sendInt16(uint16_t value) {
    uart.writechar((value >> 8) & 0xFF);
    uart.writechar(value & 0xFF);
}

// =============================================================
// TASKS
// =============================================================

void uartDataReadyCallback(void* context) {
    TaskHandle_t taskHandle = static_cast<TaskHandle_t>(context);
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    vTaskNotifyGiveFromISR(taskHandle, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}void vCommunicationTask(void* pvParameters) {
    xTaskToNotify = xTaskGetCurrentTaskHandle();
    uart.init(115200);
    uart.setReceiveCallback(uartDataReadyCallback, xTaskToNotify);

    while (1) {
        uint32_t notificationValue = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));

        if (notificationValue > 0) {
            while (uart.available()) {
                uint8_t start = uart.readchar();

                if (start == START_BYTE) {
                    // Safety: Ensure we don't get stuck waiting forever
                    // (You might want to add a timeout counter here in a real implementation)
                    while (!uart.available());
                    uint8_t type = uart.readchar();

                    // --- TYPE 1: VISION DATA (6 Bytes Payload) ---
                    // Format: [XH, XL, StartStop, YH, YL, BrakeVal]
                    if (type == VISION_BYTE) {
                        uint8_t payload[6];
                        for(int i=0; i<6; i++) {
                            while (!uart.available());
                            payload[i] = uart.readchar();
                        }
                        while (!uart.available());
                        if (uart.readchar() == STOP_BYTE) {
                            track_t trackPosition;
                            trackPosition.X = (payload[0] << 8) | payload[1];
                            trackPosition.marker = payload[2]; // Start/Stop flag
                            trackPosition.Y = (payload[3] << 8) | payload[4];
                            trackPosition.brakeVal = payload[5]; // 0-100 integer

                            xQueueSend(TrackPosQueue, &trackPosition, 0);
                            LedG.reset(); // Blink Green on vision data
                        }
                    }

                    // --- TYPE 2: PID SETTINGS (15 Bytes Payload) ---
                    // Format: [Mode, SteeringGamma, SpeedGamma, MaxSpd, MinSpd, P, I, D]
                    else if (type == PID_BYTE) {
                        uint8_t payload[15];
                        for(int i=0; i<15; i++) {
                            while (!uart.available());
                            payload[i] = uart.readchar();
                        }
                        while (!uart.available());
                        if (uart.readchar() == STOP_BYTE) {
                            #define U16(i) ((payload[i] << 8) | payload[i+1])

                            // Parse Data
                            // mode = payload[0]; // Optional: Update mode if needed
                            steeringGamma = (float)U16(1) / 100.0f;
                            speedGamma = (float)U16(3) / 100.0f; // Available if needed
                            max_speed     = U16(5);
                            min_speed     = U16(7);
                            P             = (float)U16(9) / 100.0f;
                            I             = (float)U16(11) / 100.0f;
                            D             = (float)U16(13) / 100.0f;

                            LedB.reset(); // Blink Blue on settings update
                        }
                    }

                    // --- TYPE 3: TUNING SETTINGS (6 Bytes Payload) ---
                    // Format: [BrakeWeight, AimNear, AimFar] (All x100 scaled)
                    else if (type == TUNING_BYTE) {
                         uint8_t payload[6];
                         for(int i=0; i<6; i++) {
                             while (!uart.available());
                             payload[i] = uart.readchar();
                         }
                         while (!uart.available());
                         if (uart.readchar() == STOP_BYTE) {
                             // 1. Brake Weight
                             uint16_t raw_brake = (payload[0] << 8) | payload[1];
                             brake_weight = (float)raw_brake / 100.0f;

                             // 2. Aim Weight Near
                             uint16_t raw_near = (payload[2] << 8) | payload[3];
                             aim_weight_near = (float)raw_near / 100.0f;

                             // 3. Aim Weight Far
                             uint16_t raw_far = (payload[4] << 8) | payload[5];
                             aim_weight_far = (float)raw_far / 100.0f;

                             LedR.reset(); // Blink Red on tuning update
                         }
                    }
                }
            }
        }

        // --- TELEMETRY SENDING ---
        sendByte(START_BYTE);
        sendByte(STATUS_BYTE);
        sendInt16((uint16_t)(P * 100));
        sendInt16((uint16_t)(I * 100));
        sendInt16((uint16_t)(D * 100));

        // Sending Motor/Accel PID placeholders (0) to keep packet structure valid
        sendInt16(0);
        sendInt16(0);
        sendInt16(0);

        // Send Speed
        sendInt16((uint16_t)(current_speed_m_s * 100.0f));
        sendByte(STOP_BYTE);
    }
}
//void vControlTask(void *pvParameters) {
//    // ---------------- INIT ----------------
//    // PID limits: Center 1500, Range +/- 500
//    // We increase output range slightly to allow Gamma to reach full lock smoothly
//    PID pid(0, 640, -500, 500, P, I, D);
//    DeltaTimer DTimer;
//    track_t track;
//
//    DTimer.init();
//    vTaskDelay(pdMS_TO_TICKS(4000));
//    motorServo.setDutyCycle(1500);
//
//    float last_P = P, last_I = I, last_D = D;
//    const int32_t center = 1500;
//
//    // Tuning Limits
//    const int32_t max_steer_range = 500; // 1500 +/- 500
//
//    while (1) {
//        // 1. UPDATE PID
//        if (P != last_P || I != last_I || D != last_D) {
//            pid.updateCoefficients(P, I, D);
//            last_P = P; last_I = I; last_D = D;
//        }
//
//        // 2. RECEIVE DATA
//        if (xQueueReceive(TrackPosQueue, &track, portMAX_DELAY)) {
//            uint32_t dTime = DTimer.getAndResetDeltaT();
//
//            // -------------------------------------------------
//            // A. STEERING CONTROL (Decoupled Gamma)
//            // -------------------------------------------------
//            int16_t track_position = (int16_t)track.X;
//
//            // 1. Get raw PID output (-500 to +500)
//            // Note: Changed PID init above to output -500 to 500 directly,
//            // instead of 1000-2000, to make math easier here.
//            float raw_pid = (float)pid.calculate(320, track_position, dTime);
//
//            // 2. Normalize to -1.0 to 1.0
//            float n_steer = raw_pid / max_steer_range;
//
//            // Clamp to ensure we don't crash the pow() function
//            n_steer = std::max(-1.0f, std::min(1.0f, n_steer));
//
//            // 3. Apply Gamma
//            // We take absolute value for pow(), then restore the sign
//            float curved_steer = pow(abs(n_steer), steeringGamma);
//            if (n_steer < 0) curved_steer = -curved_steer;
//
//            // 4. Convert back to PWM
//            int32_t steeringPWM = center + (int32_t)(curved_steer * max_steer_range);
//
//            // Apply Offset and Write
//            steeringServo.setDutyCycle(steeringPWM + 80);
//
//
//            // -------------------------------------------------
//            // B. SPEED CONTROL (Added Speed Gamma)
//            // -------------------------------------------------
//            if(track.marker == 1) {
//                motorServo.setDutyCycle(1500);
//            }
//            else {
//                // 1. Get base penalty (0.0 to 1.0)
//                float penalty = (float)track.brakeVal / 100.0f;
//                penalty = std::max(0.0f, std::min(1.0f, penalty));
//
//                // 2. Apply Speed Gamma
//                // Controls how quickly speed drops off as error increases
//                float curved_penalty = pow(penalty, speedGamma);
//
//                // 3. Calculate Speed
//                uint32_t speed_range = max_speed - min_speed;
//                // 1.0 - penalty means: 0 penalty = max speed
//                uint32_t final_speed = min_speed + (uint32_t)(speed_range * (1.0f - curved_penalty));
//
//                motorServo.setDutyCycle(final_speed);
//            }
//        }
//    }
//}
void vControlTask(void *pvParameters) {
	  // ---------------- INIT ----------------
	    // PID limits: Center 1500, Range +/- 500
	    // We increase output range slightly to allow Gamma to reach full lock smoothly
	    PID pid(0, 640, -500, 500, P, I, D);
	    DeltaTimer DTimer;
	    track_t track;

	    DTimer.init();
	    vTaskDelay(pdMS_TO_TICKS(4000));
	    motorServo.setDutyCycle(1500);

	    float last_P = P, last_I = I, last_D = D;
	    const int32_t center = 1500;

	    // Tuning Limits
	    const int32_t max_steer_range = 500; // 1500 +/- 500

    // Ensure Gamma isn't 0 (which would lock steering) or uninitialized
    if (steeringGamma < 0.1) steeringGamma = 1.0;

    while (1) {
    	// 1. UPDATE PID
    	        if (P != last_P || I != last_I || D != last_D) {
    	            pid.updateCoefficients(P, I, D);
    	            last_P = P; last_I = I; last_D = D;
    	        }


        if (xQueueReceive(TrackPosQueue, &track, portMAX_DELAY)) {
            uint32_t dTime = DTimer.getAndResetDeltaT();
            int16_t track_position = (int16_t)track.X;

            // 1. RAW PID
            float raw_pid = (float)pid.calculate(320, track_position, dTime);

            // 2. NORMALIZE
            float n_steer = raw_pid / max_steer_range;
            n_steer = std::max(-1.0f, std::min(1.0f, n_steer));

            // 3. APPLY GAMMA (Fixed abs bug)
            float curved_steer = pow(std::abs(n_steer), steeringGamma);
            if (n_steer < 0) curved_steer = -curved_steer;

            // 4. CONVERT TO PWM
            int32_t steeringPWM = center + (int32_t)(curved_steer * max_steer_range);

            // Apply Offset
            steeringServo.setDutyCycle(steeringPWM + 80);

            // --- DEBUGGING BLOCK (Remove after fixing) ---
            // If the car doesn't turn, look at "Out" in the serial monitor.
            // If "Raw" is 50 but "Out" is 1, your P-gain is too low for this Gamma.
            static uint32_t printTimer = 0;

            // ---------------------------------------------


            // -------------------------------------------------
            // B. SPEED CONTROL (Added Speed Gamma)
            // -------------------------------------------------
            if(track.marker == 1) {
                motorServo.setDutyCycle(1500);
            }
            else {
                // 1. Get base penalty (0.0 to 1.0)
                float penalty = (float)track.brakeVal / 100.0f;
                penalty = std::max(0.0f, std::min(1.0f, penalty));

                // 2. Apply Speed Gamma
                // Controls how quickly speed drops off as error increases
                float curved_penalty = pow(penalty, speedGamma);

                // 3. Calculate Speed
                uint32_t speed_range = max_speed - min_speed;
                // 1.0 - penalty means: 0 penalty = max speed
                uint32_t final_speed = min_speed + (uint32_t)(speed_range * (1.0f - curved_penalty));

                motorServo.setDutyCycle(final_speed);
            }

        }
    }
}
void vSpeedControlTask(void *pvParameters)
{

    g_first_pulse_received = false;
    g_pulse_interval_ticks = 0;

    while (1)
    {
        TickType_t now = xTaskGetTickCount();
        TickType_t last_irq = g_last_pulse_tick; // Atomic read
        TickType_t interval = g_pulse_interval_ticks;

        // 1. Check for Timeout (Car stopped)
        if (g_first_pulse_received && (now - last_irq) > SPEED_TIMEOUT_TICKS) {
            current_speed_m_s = 0.0f;
            g_pulse_interval_ticks = 0;
        }
        // 2. Calculate Speed
        else if (interval > 0) {
            // Formula: Speed = Distance / Time
            // Time (seconds) = Interval_Ticks / Ticks_Per_Second

            float time_seconds = (float)interval / (float)configTICK_RATE_HZ;
            current_speed_m_s = WHEEL_CIRCUMFERENCE_M / time_seconds;
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
//
//void vSpeedControlTask(void *pvParameters)
//{
//    bool prev_state = false;
//    TickType_t last_tick = xTaskGetTickCount();
//    const TickType_t sample_period = pdMS_TO_TICKS(1000); // 100 ms measurement window
//
//    while (1)
//    {
//        // Read Hall sensor input
//        bool current_state = (sp_gpio.read() != 0);
//
//        // Rising-edge detection
//        if (current_state && !prev_state) {
//            hall_counter++;
//        }
//        prev_state = current_state;
//
//        // Periodically calculate speed
//        TickType_t now = xTaskGetTickCount();
//        if ((now - last_tick) >= sample_period)
//        {
//            float dt = (float)(now - last_tick) / (float)configTICK_RATE_HZ;
//
//            if (dt > 0.0f) {
//                // speed = distance / time
//                current_speed_m_s = (hall_counter * WHEEL_CIRCUMFERENCE_M) / dt;
//            }
//
//            hall_counter = 0;
//            last_tick = now;
//        }
//
//        vTaskDelay(pdMS_TO_TICKS(2));
//    }
//}

// =============================================================
// MAIN
// =============================================================

int main(void) {

    LedR.init(); LedG.init(); LedB.init();
    LedR.set();  LedG.set();  LedB.reset();
    SW2.init(); SW3.init();

        sp_gpio.init();
        // Enable interrupt on Rising Edge (0x09)
        sp_gpio.attachInterrupt(hallSensorCallback, IRQ_TYPE_RISING_EDGE);

    steeringServo.init();
    motorServo.init();
    motorServo.setDutyCycle(1500);
    steeringServo.setDutyCycle(1500);


    while(SW3.read() == 0){
        if(SW2.read() == 1){
            mode = (mode + 1) % 3;

        }
        switch (mode) {
        		case 0: //red led. FAST MODE
        			steeringGamma = 1.0;
        			speedGamma = 1.0;
        			max_speed = 1550;
        			min_speed = 1550;
        			P = 1.8;
        			I = 0.0;
        			D = 1.0;
        			break;
        		case 1: //green led. MID MODE
        			steeringGamma = 1.0;
        			speedGamma = 1.0;
        			max_speed = 1550;
        			min_speed = 1550;
        			P = 1.8;
        			I = 0.0;
        			D = 1.0;
        			break;
        		case 2: //blue led. SAFE MODE
        			steeringGamma = 1.0;
        			speedGamma = 1.0;
        			max_speed = 1550;
        			min_speed = 1550;
        			P = 1.8;
        			I = 0.0;
        			D = 1.0;
        			break;
        		default:
        			break;
        	}
    }
    LedR.set(); LedG.set(); LedB.set();



    TrackPosQueue = xQueueCreate(1, sizeof(track_t));

    xTaskCreate(vCommunicationTask, "CommTask", configMINIMAL_STACK_SIZE + 200, NULL, 3, NULL);
    xTaskCreate(vControlTask, "ControlTask", configMINIMAL_STACK_SIZE + 300, NULL, 4, NULL);
    xTaskCreate(vSpeedControlTask, "SpeedTask", configMINIMAL_STACK_SIZE + 100, NULL, 2, NULL);

    vTaskStartScheduler();///sdcard/CoralCode_tcp/build$ ./TCPserver
    while(1);
    return 0;
}
