# TivaC3 Smart Home Firmware

Bare-metal C firmware for a **TI Tiva C Series (TM4C123GH6PM)** smart home node. Built with direct register-level peripheral configuration (no RTOS, no interrupt-driven drivers) in Code Composer Studio, it monitors room temperature and door state, drives two AC/DC load relays (lamp and plug), displays live temperature on an I2C 16×2 LCD, and communicates with a companion mobile app over Bluetooth UART.

---

## Features

- **Remote Load Control:** Independently switch a lamp relay and a plug relay via Bluetooth commands with command acknowledgments (`ACK`) and glitch-free power-up initialization.
- **Temperature Monitoring & Threshold Alarm:** Samples an LM35 analog sensor at 1 Hz using ADC0 with 16× hardware oversampling, displays temperature to 0.1 °C resolution on a 16×2 LCD, and pushes `ALARM:1` / `ALARM:0` notifications when temperature crosses a configurable threshold (default `30 °C`).
- **Debounced Door Sensing:** Monitors a magnetic reed switch with a 30 ms software debounce filter and pushes `DOOR:OPEN` / `DOOR:CLOSED` events on state changes.
- **Fault-Tolerant I2C LCD Driver:** Auto-detects PCF8574 (`0x20–0x27`) and PCF8574A (`0x38–0x3F`) I2C backpacks, guards every transfer with timeouts so a disconnected display never stalls the main loop, and automatically re-initializes the LCD if it recovers after an I2C glitch or late power-up.
- **Deterministic Non-Blocking Super-Loop:** Uses a polled 24-bit SysTick millisecond timebase and non-blocking UART line buffering.

---

## System Architecture

### Hardware Block Diagram

```mermaid
flowchart LR
    APP["Mobile App\n(Bluetooth Serial)"] <-->|"SPP (9600 8N1)"| BT["Bluetooth Module\n(HC-05 / HC-06)"]

    subgraph MCU["TI TM4C123GH6PM (16 MHz)"]
        UART1["UART1\nPB0 (RX) / PB1 (TX)"]
        I2C0["I2C0 (100 kHz)\nPB2 (SCL) / PB3 (SDA)"]
        ADC0["ADC0 SS3\nPE3 (AIN0, 16x Avg)"]
        GPIOA_IN["GPIO Port A Input\nPA4 (Pull-up)"]
        GPIOA_OUT["GPIO Port A Output\nPA2 / PA3 (Push-Pull)"]
        SYSTICK["SysTick Timer\n(1 ms Polled Timebase)"]
    end

    BT <-->|"TX / RX"| UART1
    I2C0 -->|"I2C"| LCD["16x2 HD44780 LCD\n(PCF8574 Backpack)"]
    LM35["LM35 Temp Sensor\n(10 mV/°C)"] -->|"Analog"| ADC0
    DOOR["Magnetic Reed Switch\n(to GND)"] -->|"Active-Low"| GPIOA_IN
    GPIOA_OUT -->|"PA2"| LAMP["Lamp Relay\n(Active-High)"]
    GPIOA_OUT -->|"PA3"| PLUG["Plug Relay\n(Active-High)"]
```

### Firmware Super-Loop Flow

```mermaid
flowchart TD
    START(["Reset / main()"]) --> INIT["App_Init()\nInit SysTick, UART1, Relays,\nDoor, LM35, and I2C LCD"]
    INIT --> LOOP{"App_Task()\nMain Loop"}

    LOOP --> DOOR_CHK["Door_Update()\n30 ms debounce on PA4"]
    DOOR_CHK -->|"State changed"| SEND_DOOR["Send DOOR:OPEN / DOOR:CLOSED"]
    DOOR_CHK -->|"No change"| TEMP_CHK
    SEND_DOOR --> TEMP_CHK

    TEMP_CHK{"1000 ms elapsed?"}
    TEMP_CHK -->|"Yes"| READ_TEMP["LM35_ReadTenthsC()\nSend TEMP:x.y\nEvaluate Alarm\nUpdate LCD (auto-recover I2C)"]
    TEMP_CHK -->|"No"| BT_CHK
    READ_TEMP --> BT_CHK

    BT_CHK{"BT_ReadLine()\nComplete line?"}
    BT_CHK -->|"Yes"| PARSE["Process_Line()\nLAMP / PLUG / LIMIT / STATUS?"]
    BT_CHK -->|"No"| LOOP
    PARSE --> LOOP
```

---

## Hardware Pinout

| Peripheral / Module | MCU Pin | Internal Module | Configuration / Notes |
| :--- | :--- | :--- | :--- |
| Bluetooth RX (from BT TX) | `PB0` | `UART1` | 9600 baud, 8N1, FIFO enabled |
| Bluetooth TX (to BT RX) | `PB1` | `UART1` | 9600 baud, 8N1, FIFO enabled |
| LCD I2C Clock (SCL) | `PB2` | `I2C0` | 100 kHz Standard Mode |
| LCD I2C Data (SDA) | `PB3` | `I2C0` | 100 kHz, open-drain enabled |
| LM35 Temperature Sensor | `PE3` | `ADC0` (`AIN0`) | SS3, software trigger, 16× HW averaging |
| Lamp Relay Control | `PA2` | `GPIO Port A` | Push-pull output, active-high, starts `LOW` |
| Plug Relay Control | `PA3` | `GPIO Port A` | Push-pull output, active-high, starts `LOW` |
| Magnetic Door Switch | `PA4` | `GPIO Port A` | Input with internal pull-up (`LOW` = closed, `HIGH` = open) |

> **PCF8574 Backpack Mapping:** `P0 = RS`, `P1 = RW` (kept low), `P2 = EN`, `P3 = Backlight`, `P4–P7 = D4–D7` (4-bit mode).

---

## Bluetooth Serial Protocol

All messages are ASCII lines terminated by `\n` (`\r` is ignored if `\r\n` is sent). Maximum command buffer length is 64 bytes; oversized lines are discarded until the next newline.

### Commands (Phone → Board)

| Command | Action | Board Response |
| :--- | :--- | :--- |
| `LAMP:1` / `LAMP:0` | Turn lamp relay ON / OFF | `ACK:LAMP:1` / `ACK:LAMP:0` |
| `PLUG:1` / `PLUG:0` | Turn plug relay ON / OFF | `ACK:PLUG:1` / `ACK:PLUG:0` |
| `LIMIT:<n>` | Set temperature alarm threshold in whole °C (e.g., `LIMIT:28`) | `ACK:LIMIT:<n>` (+ `ALARM:<0\|1>` if state changes) |
| `STATUS?` | Request full state snapshot | 5 lines: `ACK:LAMP:<0\|1>`, `ACK:PLUG:<0\|1>`, `DOOR:<OPEN\|CLOSED>`, `TEMP:<x.y>`, `ALARM:<0\|1>` |

### Asynchronous Telemetry & Events (Board → Phone)

| Message | Trigger | Example |
| :--- | :--- | :--- |
| `TEMP:<x.y>` | Sent every 1000 ms | `TEMP:27.5` |
| `ALARM:1` / `ALARM:0` | Sent on state change when `temp > limit` | `ALARM:1` |
| `DOOR:OPEN` / `DOOR:CLOSED` | Sent on debounced reed-switch transition | `DOOR:OPEN` |

### Example Session

```mermaid
sequenceDiagram
    participant App as Mobile App
    participant MCU as TM4C123 Firmware

    App->>MCU: STATUS?
    MCU-->>App: ACK:LAMP:0
    MCU-->>App: ACK:PLUG:0
    MCU-->>App: DOOR:CLOSED
    MCU-->>App: TEMP:26.4
    MCU-->>App: ALARM:0

    App->>MCU: LAMP:1
    MCU-->>App: ACK:LAMP:1

    Note over MCU: 1 second periodic tick
    MCU-->>App: TEMP:26.5

    App->>MCU: LIMIT:25
    MCU-->>App: ACK:LIMIT:25
    MCU-->>App: ALARM:1

    Note over MCU: Reed switch opens (30 ms debounced)
    MCU-->>App: DOOR:OPEN
```

---

## Project Structure

```text
.
├── main.c                        # Entry point (App_Init + infinite App_Task loop)
├── app.c / app.h                 # Application state, protocol parser, alarm logic, LCD sync
├── bluetooth.c / bluetooth.h     # UART1 register driver & non-blocking line reader
├── lm35.c / lm35.h               # ADC0 SS3 driver with 16x averaging (0.1 °C output)
├── lcd.c / lcd.h                 # I2C0 master driver & HD44780/PCF8574 4-bit LCD controller
├── door.c / door.h               # PA4 reed-switch driver with 30 ms debounce
├── relay.c / relay.h             # PA2/PA3 relay output driver
├── timebase.c / timebase.h       # Polled 24-bit SysTick 1 ms counter
├── tm4c123gh6pm.cmd              # Linker command script
├── tm4c123gh6pm_startup_ccs.c    # Startup & vector table
└── targetConfigs/                # CCS Stellaris ICDI target configuration
```

---

## Build & Flash

### Prerequisites
- **Hardware:** TI EK-TM4C123GXL LaunchPad (TM4C123GH6PM)
- **IDE:** Code Composer Studio (Theia-based) with **TI ARM Clang (`ticlang`)** compiler
- **Headers:** TivaWare `inc/tm4c123gh6pm.h` configured in the project include paths

### Steps
1. Open Code Composer Studio and import this directory (`File → Import Projects`).
2. Verify the TivaWare include path in project properties points to your local TivaWare installation.
3. Connect the Tiva C LaunchPad over USB (Stellaris ICDI).
4. Build (`Project → Build Project`) and flash/debug (`Run → Debug`).

---

## Design Notes & Limitations

- **Clock assumption:** All timing calculations (`UART1` 9600 baud, `I2C0` 100 kHz, and `SysTick` 1 ms) assume the default **16 MHz** internal oscillator. Changing the system clock requires updating `timebase.c`, `bluetooth.c`, and `lcd.c`.
- **Polled SysTick:** `Time_Millis()` does not use an interrupt and wraps every ~1.048 s at 16 MHz, so it must be called at least once per second (guaranteed by the non-blocking main loop).
- **Relay polarity:** `relay.c` drives relays as **active-high** (`1` = ON, `0` = OFF). If using active-low relay modules, invert the logic in `Relay_Write()`.
