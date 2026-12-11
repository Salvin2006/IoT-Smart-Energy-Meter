IoT Smart Grid Projects (ESP32)

Two ESP32 projects for smart grid and energy management, built with PlatformIO in VS Code and FreeRTOS.

Project	What it does
energy-meter/	IoT Smart Energy Meter with Load Control: measures voltage, current, real power, power factor and energy, shows them on a web dashboard, and opens a relay automatically on overcurrent.
theft-detector/	Line-Loss and Power Theft Identifier: compares current at the supply end with current at the load end and raises an alarm when the difference stays above a threshold.

Both projects share one sensing library in shared/PowerSensor.

Status
Simulation (SIMULATION_MODE 1): the energy meter's sampling, power maths and overcurrent trip are verified in Wokwi.
Theft detector: the detection logic can be tested on a single simulated board (SINGLE_BOARD_TEST 1). The two-board wireless link needs real hardware.
Real sensors: not yet calibrated or tested. Treat the scale factors in config.h as starting points.
Repository layout
.
├── shared/PowerSensor/        RMS voltage/current, real power, PF (with simulation mode)
├── energy-meter/
│   ├── platformio.ini
│   ├── diagram.json, wokwi.toml
│   ├── include/config.h       pins, calibration, trip limit, simulation flag
│   ├── src/main.cpp           FreeRTOS tasks + REST API
│   └── data/                  dashboard (index.html, style.css, app.js) -> LittleFS
└── theft-detector/
    ├── platformio.ini         two environments: supply_node, load_node
    ├── include/config.h, packet.h
    ├── src/supply_node.cpp    measures supply current, sends over ESP-NOW
    ├── src/load_node.cpp      measures load current, compares, alarms, hosts dashboard
    └── data/index.html        alert dashboard
How it works
Energy meter
sensorTask samples voltage and current for 200 ms (10 mains cycles at 50 Hz), then computes Vrms, Irms, real power, apparent power, PF and accumulated kWh.
protectionTask receives each reading through a FreeRTOS queue. After 3 consecutive readings above the current limit it opens the relay and latches a trip.
An async web server serves the dashboard from LittleFS and a small REST API.
Theft detector
The supply node measures current at the supply end and sends it once per second over ESP-NOW.
The load node measures current at the load end, runs a SoftAP (TheftGuard) and compares the two values.
Alarm condition: supply - load > max(0.30 A, 10% of supply) for 3 consecutive checks. The alarm drives a buzzer and LED and latches until acknowledged.
If no packet arrives for 5 s, the load node raises "supply node offline", since a dead link may itself be tampering.
Hardware
Part	Used for
ESP32 DevKit (x1 for the meter, x2 for the theft detector)	Controller
ZMPT101B module	Mains voltage sensing (meter only)
ACS712-20A module	Current sensing
Opto-isolated relay module	Load cutoff (meter)
Active buzzer + LED	Alarm (theft load node)
10k + 20k resistors	Divider for the ACS712 output (5 V to 3.3 V safe)
Pins
Signal	Energy meter	Theft detector
Voltage sensor	GPIO34	n/a
Current sensor	GPIO35	GPIO35
Relay	GPIO26 (active-low)	n/a
Buzzer	n/a	GPIO25
Alarm LED	n/a	GPIO2

Use ADC1 pins only (GPIO32 to 39). ADC2 does not work while WiFi is on.

Hardware notes
The ACS712 outputs up to 5 V, so feed GPIO35 through the 10k/20k divider.
Check the ZMPT101B output swing with a scope or by adjusting its trimmer so the signal peak stays below 3.3 V.
Calibrate with a multimeter: set V_SCALE (volts per ADC count) and I_SCALE (amps per ADC count) in include/config.h.
Getting started
Requirements
VS Code with the PlatformIO IDE extension
Optional: Wokwi Simulator extension for simulation
Energy meter
Open the energy-meter folder in VS Code.
Edit include/config.h: set WIFI_SSID / WIFI_PASS (keep Wokwi-GUEST and an empty password for Wokwi).
Build with the checkmark in the status bar.
Real board: run PlatformIO > Project Tasks > Platform > Upload Filesystem Image, then Upload. Open the serial monitor, read the IP address, and open it in a browser.
Simulation: build, then run Wokwi: Start Simulator.

To test the trip, change simAmps in src/main.cpp to a value above the limit (default limit 5 A), rebuild and restart. The serial output shows OVERCURRENT TRIP: relay opened.

Theft detector
Open the theft-detector folder and pick the load_node environment.
Single-board test: keep SINGLE_BOARD_TEST 1, build, start Wokwi, and type t (tap), n (normal) or a (acknowledge) in the Wokwi serial monitor.
Two boards: set SINGLE_BOARD_TEST 0, flash and upload the filesystem for load_node, copy the MAC it prints into LOAD_NODE_MAC in config.h, then flash supply_node to the second board.
Join the TheftGuard WiFi (password in config.h) and open http://192.168.4.1.
Configuration flags
Flag	File	Meaning
SIMULATION_MODE	both config.h	1 = synthetic waveforms, 0 = real ADC readings
SINGLE_BOARD_TEST	theft-detector/include/config.h	1 = fake the supply node locally
OVERCURRENT_DEFAULT_A	energy-meter/include/config.h	Trip limit in amps
THEFT_ABS_A, THEFT_PCT	theft-detector/include/config.h	Detection thresholds
Energy meter API
Method	Endpoint	Purpose
GET	/api/data	Voltage, current, power, PF, energy, relay and trip state
POST	/api/relay?state=on|off	Switch the relay (ON also clears a trip)
POST	/api/limit?amps=5.0	Set the overcurrent limit
POST	/api/sim?amps=7&phi=30	Change the fake load (simulation mode only)



Limitations
The ACS712 is noisy below about 0.5 A and the ESP32 ADC is nonlinear. For better accuracy use a clamp CT with a burden resistor or a metering IC such as the ATM90E26.
The theft detector only catches taps between the two sensors. A tap downstream of the load node is invisible, and a load that switches rapidly can cause transient false alerts (the 3-sample confirmation filters most of them).
Alerts are local (buzzer, LED, SoftAP dashboard). Remote notifications (MQTT, Telegram) are not implemented.
Safety

This project is designed to sense mains voltage and switch mains loads. Mains can kill.

Develop and test in simulation and at low voltage first.
Use an isolated relay module, proper fusing and an insulated enclosure.
Do not connect mains unless you know how to do it safely, or get a qualified person to review the wiring.
License

