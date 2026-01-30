# Racing Control System
---

## ## Directory Structure

### ### 📂 Coral

The "brain" of the vehicle, responsible for high-speed image processing.

* **Vision Pipeline**: Processes raw camera frames using OpenCV to identify track limits and line center-points.
* **Multi-Scanline Logic**: Uses "near" and "far" horizons to anticipate upcoming curves and calculate steering targets.
* **UDP Streaming**: Encodes the processed video with an overlay and streams it to the GUI for live monitoring.
* **TCP Communication**: Acts as a bridge, receiving tuning parameters from the GUI and forwarding them to the MCU.

### ### 📂 MCU

The "muscle" of the vehicle, handling the low-latency hardware execution.

* **Control Loop**: Runs the primary PID algorithms for steering and acceleration.
* **Command Parser**: Safely updates system configurations (like PID constants, speed limits, and vision thresholds) using mutexes to ensure thread safety.
* **Hardware Interface**: Directs the motors and servos based on vision data received from the Coral.
* **Supported Commands**: Allows dynamic updates for keys such as `P`, `I`, `D`, `SPD_MIN`, `SPD_MAX`, and `A_BRK` (Alpha Brake).

### ### 📂 GUI

The telemetry and tuning hub for the operator.

* **Live Telemetry**: Real-time graphing of motor speed, track position error, and line visibility area.
* **Remote Tuning**: Provides a control panel to send new PID and steering weights to the car while it is driving.
* **Live Video**: A VLC-integrated panel that displays the Coral's processed vision feed.
* **Data Analysis**: Includes a "Lap Analyzer" that checks for steering "wobble" or understeer and recommends specific PID adjustments.

---

## ## Core System Logic

### ### Vision-to-Control Flow

1. **Detection**: The Coral captures a frame and generates a "Solid Road Reconstruction" (a binary mask of the track).
2. **Targeting**: The system calculates a `finalTargetX` by weighting the center of the track at different distances (Near vs. Far).
3. **Braking**: A `brakeFactor` is calculated based on curve severity; if the track curves sharply, the system automatically signals the MCU to slow down.
4. **Execution**: The MCU receives the `VISION_BYTE` packet via Serial, extracts the target coordinates, and updates the motor PWM.

### ### Safety Features

* **Mutex-Protected Config**: The MCU uses `xSemaphoreTake` to prevent memory corruption when the GUI updates tuning parameters during a race.
* **Watchdog/Loss of Track**: If the vision system loses the line, a "Panic Brake" (`brakeFactor = 1.0`) is triggered to stop the vehicle safely.
* **Thread Safety**: The GUI uses a snapping window manager and safety checks to ensure the application remains stable even if telemetry windows are closed during operation.

---

## ## Getting Started

For detailed setup instructions, including VLC 64-bit installation and networking the Coral to your PC, please see the **Setup Guide** located in the `GUI` folder.

