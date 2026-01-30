## 1. VLC 64-bit Installation

The dashboard uses `python-vlc` to render the live stream. For this to work, the VLC architecture must match your Python architecture (typically 64-bit).

1. **Download**: Visit the [Official VLC Download Page](https://www.videolan.org/vlc/).
2. **Select Version**: Click the dropdown arrow next to the download button and choose **Windows 64-bit**.
3. **Installation Path**: Install to the default directory: `C:\Program Files\VideoLAN\VLC`.
4. **Verification**: Ensure `libvlc.dll` is present in the installation folder.

---

## 2. Configuration & Paths

The system is designed to automatically find the VLC libraries if installed in the standard directory.

* **GUI Path Logic**: In `gui.py`, the application explicitly adds the VLC directory to the DLL search path before importing the `vlc` module to prevent "Module Not Found" errors on Windows.
* **Config Files**: The system generates `config.json` and `last_values.json` to remember your IP addresses and tuning parameters between sessions.

---

## 3. Network Architecture

The system utilizes two distinct communication channels:

### Telemetry Channel (TCP)

* **Coral (Server)**: Listens on port `5000`.
* **GUI (Client)**: Connects to the Coral's IP to send PID tuning values and receive real-time speed/position data.
* **Data Format**: Semi-colon separated strings (e.g., `P=2.0;I=0.0;D=1.0;`).

### Video Channel (UDP)

* **Coral (Source)**: Streams processed OpenCV frames via the `UDPStreamer` class.
* **GUI (Sink)**: VLC opens a network stream at `udp://@:8554` with low-latency settings (`network-caching=100`).

---

## 4. Setting up the Connection

### Step 1: Coral Server Setup

In `main.cpp`, ensure the `UDPStreamer` is initialized with the IP address of your **Windows PC**:

```cpp
UDPStreamer streamer("192.168.137.1", 8554, 640, 480, 30, 1000); // Change to your PC IP

```

### Step 2: GUI Client Setup

1. Run `python main.py`.
2. An IP prompt will appear. Enter the **Google Coral's IP address**.
3. Click **Connect** to initialize the TCP telemetry and start the VLC video stream.

---

## 5. Troubleshooting

* **Black Video Screen**: Ensure the Coral is successfully capturing frames and that no firewall is blocking port `8554`.
* **VLC Errors**: If the app crashes immediately, verify that you installed the **64-bit** version of VLC, not the 32-bit (x86) version.
* **TCP Timeout**: Verify you can ping the Coral from your Windows command prompt (`ping <coral-ip>`).
