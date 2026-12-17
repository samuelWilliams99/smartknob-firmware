# Firmware source structure

This document describes the hand-written C++ firmware below `firmware/src`. It
is intended as a map for contributors who are new to the repository. Files
under `assets/` and `proto/proto_gen/` are generated or data-heavy and should
generally be rebuilt from their source assets or schemas rather than edited
directly.

## Startup and ownership

`main.cpp` is the firmware entry point. Arduino's `setup()` creates the shared
configuration, starts each enabled FreeRTOS task, wires state queues to the
root coordinator, restores persisted settings, and deletes the Arduino loop
task.

## Project architecture diagram

```mermaid
flowchart TD
    Setup["main.cpp / setup()"]
    Root["RootTask<br/>system coordinator"]
    Motor["MotorTask<br/>FOC + encoder"]
    Display["DisplayTask<br/>LVGL + page manager"]
    Network["Network tasks<br/>Wi-Fi · MQTT · Spotify"]
    Sensors["SensorsTask"]
    FuelGauge["FuelGaugeTask<br/>BQ27427"]
    LEDs["LedRingTask"]
    Reset["ResetTask"]
    Power["PowerTask<br/>boost + power button"]
    Events[("Shared event queue")]
    MotorNotify["MotorNotifier"]
    Config["Configuration<br/>persistent settings"]

    Setup --> Root
    Setup --> Motor
    Setup --> Display
    Setup --> Network
    Setup --> Sensors
    Setup --> FuelGauge
    Setup --> LEDs
    Setup --> Reset
    Setup --> Power

    Motor -- "knob state queue" --> Root
    Root -- "app state queue" --> Display
    Network -- "connectivity / app-sync queues" --> Root
    Sensors -- "sensor-state queue" --> Root
    FuelGauge -- "battery state + percentage delta events" --> Events
    Network -. "Wi-Fi, MQTT, Spotify events" .-> Events
    Sensors -. "sensor events" .-> Events
    Reset -. "reset events" .-> Events
    Power -. "short-press / shutdown events" .-> Events
    Display -. "onboarding / UI events" .-> Events
    Events --> Root

    Root --> Config
    Config --> Root
    Display -- "motor config requests" --> MotorNotify
    MotorNotify -- "configuration queue" --> Root
    Root -- "motor command queue" --> Motor

    subgraph UI["DisplayTask UI"]
        LVGL["LVGL display + page manager"]
        Modes["OnboardingFlow<br/>ErrorHandlingFlow"]
        AppModes["DemoApps · HassApps<br/>SpotifyStandalone"]
        Registry["Apps registry + MenuApp"]
        App["Concrete App instances"]
        Pages["App pages"]
        LVGL --- Modes
        LVGL --- AppModes
        AppModes --> Registry
        Registry --> App
        App --> Pages
    end
    Display --- UI
```

`root_task.cpp`/`root_task.h` is the central coordinator. It:

- receives motor knob state and distributes it to the display and apps;
- connects configuration, serial, MQTT, Wi-Fi, sensor, LED, and reset services;
- applies protobuf/plaintext commands received over USB serial;
- changes operating modes such as onboarding, demo, Home Assistant, and Spotify;
- owns the shared application synchronization and latest-state queues.

The base `Task<T>` template in `task.h` reduces boilerplate by creating a
FreeRTOS task and invoking a derived protected `run()` method on the task core.
`semaphore_guard.h` provides exception-safe scoped locking for FreeRTOS mutexes.

## Major source areas

| Path | Responsibility |
| --- | --- |
| `firmware/src/apps/` | The `App` base class, app registry, menu, demo apps, and concrete Home Assistant/control apps. |
| `firmware/src/apps/battery/` | Built-in battery-status app with fuel-gauge estimates and LED-ring percentage display. |
| `firmware/src/display/` | LVGL hardware driver, page manager, display configuration, and LVGL page implementations. |
| `firmware/src/error_handling_flow/` | Recovery/reset UI and reset-task coordination. |
| `firmware/src/events/` | Shared application and MQTT/system event structures. |
| `firmware/src/fuel_gauge_task.*` | BQ27427 sampling for state of charge, charging current, and estimated time remaining. |
| `firmware/src/i2c_bus.*` | Shared I²C initialization and transaction mutex for the ambient/proximity sensors and fuel gauge. |
| `firmware/src/led_ring/` | Addressable LED-ring task, visual-state effects, and the timed priority battery-level display. |
| `firmware/src/motor_foc/` | SimpleFOC motor task, calibration, encoder selection, and haptic/torque control. |
| `firmware/src/motors/` | Motor-specific pins, electrical constants, and motor profiles. |
| `firmware/src/navigation/` | Navigation event definitions shared by pages and apps. |
| `firmware/src/network/` | Wi-Fi, HTTP, MQTT, and Spotify network tasks and API helpers. |
| `firmware/src/notify/` | Adapters that deliver motor/configuration/network notifications to UI flows and apps. |
| `firmware/src/onboarding_flow/` | Wi-Fi, Home Assistant, Spotify, and operating-mode onboarding screens. |
| `firmware/src/power_task.*` | Boost-converter enable and power-button monitoring, including short-press and shutdown events. |
| `firmware/src/proto/` | Protobuf serialization, serial protocol framing, CRC helpers, and generated message bindings. |
| `firmware/src/sensors/` | Strain/weight and proximity sensor sampling and calibration. |
| `firmware/src/assets/` | Generated LVGL fonts and image declarations. |

## Application model

The app framework has two levels:

1. `App` is a single interactive entity or utility. It owns a LVGL screen,
   friendly name/icon metadata, navigation neighbors, and a motor
   configuration.
2. `Apps` is a registry for app instances. It dispatches knob state, Home
   Assistant MQTT updates, and system state to the active app. It also owns the
   menu app used to navigate between registered entities.

Concrete apps live in `apps/*`, with larger screens split into `pages/` when
the UI has multiple views.

## State and queue flow

The central runtime uses FreeRTOS queues and notifiers rather than direct
cross-task calls wherever possible:

- the motor task publishes `PB_SmartKnobState` to listeners;
- the root task applies configuration and publishes application state;
- the display task listens for knob-state changes and renders pages/apps;
- Wi-Fi, MQTT, sensors, and reset tasks publish or consume shared events;
- notifier classes translate UI/configuration requests into task commands.

Queue ownership is established in `root_task.cpp` and in `main.cpp` by passing
listener queues into `addListener()` or notifier setup methods.

## Configuration

`configuration.cpp` owns persisted settings and exposes a thread-safe interface
for:

- motor calibration and pole/direction configuration;
- Wi-Fi and MQTT credentials;
- Spotify OAuth information;
- operating-system/app mode;
- Home Assistant app/entity settings.

The persistent storage format should be treated as device state: make changes
backward-compatible and update load/save behavior together.

`FuelGaugeTask` samples the BQ27427 on the shared I²C bus. Battery events carry
the current percentage, a signed one-point delta (zero for periodic status
updates), charging state, and estimated seconds to empty or full (`-1` when
that estimate is unavailable). `RootTask` shows the battery ring at 10% while
discharging, flashes it at 5%, and requests the standard power-task shutdown
sequence at 1% or below.

## Build-time configuration

Hardware and feature selection comes from `app_config.h`, `platformio.ini`, and
motor-specific headers. Common switches include display, LEDs, Wi-Fi, MQTT,
sensor/encoder selection, and motor polarity/calibration behavior.

Before changing hardware behavior, inspect:

- `motors/motor_config.h` and the selected profile in `motors/`;
- `motor_foc/` for encoder and FOC constants;
- `app_config.h` and `platformio.ini` for compile-time feature flags;
- the matching task header for queue and listener contracts.

## Generated code

Do not hand-edit:

- Nanopb output under `proto/proto_gen/`;
- LVGL font/image C data under `assets/fonts/` and `assets/images/`;
- generated assets referenced by `icons.h`.

Update the `.proto` schemas, generation scripts, or source artwork and then
regenerate the outputs.
