# Project 1: Narrow Bridge Simulation

**Author:** Ma Laura Sánchez Hernández  
**Date:** March 2026

---

## Description

Simulation of the **Narrow Bridge** problem using POSIX threads (`pthreads`).

Current project status:
- Simulation with configurable time and orderly shutdown (pending crossings are allowed to complete).
- Three control modes: Carnage, Traffic Lights, and Traffic Officer.
- Arrivals by exponential distribution per direction.
- Random speed per direction.
- Crossing modeled by time (length/speed).

---

## Project Structure

```
proyecto1/
├── main.c                   # Main program
├── config.c / config.h      # Configuration file reading
├── bridge.c / bridge.h      # Bridge state and synchronization logic
├── vehicle.c / vehicle.h    # Vehicle threads and generators
├── traffic_controller.c     # Traffic light and traffic officer modes
├── traffic_controller.h     
├── sim_time.c / sim_time.h  # Relative time and synchronized logging
├── bridge.conf              # Example configuration file
├── Makefile                 # Build system
└── README.md                # This file
```

---

## Dependency Installation

```bash
sudo apt-get install gcc make
```

---

## Compilation

```bash
cd proyecto1/
make
```

---

## Usage

```bash
./puente <configuration_file>
```

**Example:**

```bash
./puente bridge.conf
```

---

## Configuration File

The program reads all its parameters from a text file with the format `key = value`.

| Parameter | Description | Example |
|---|---|---|
| `modo` | 1 = Carnage, 2 = Traffic Lights, 3 = Officer | `1` |
| `longitud_puente` | Bridge length (m) | `25.0` |
| `duracion_simulacion` | Total duration (s) | `15.0` |
| `este_media_llegada` | Exponential mean of East arrivals (s) | `2.5` |
| `oeste_media_llegada` | Exponential mean of West arrivals (s) | `2.0` |
| `este_velocidad_min` | Minimum speed East (m/s) | `8.0` |
| `este_velocidad_max` | Maximum speed East (m/s) | `15.0` |
| `oeste_velocidad_min` | Minimum speed West (m/s) | `8.0` |
| `oeste_velocidad_max` | Maximum speed West (m/s) | `18.0` |
| `este_velocidad_promedio` | Target average speed East (m/s) | `12.0` |
| `oeste_velocidad_promedio` | Target average speed West (m/s) | `12.0` |
| `porcentaje_ambulancia_este` | % of ambulances in East arrivals | `15.0` |
| `porcentaje_ambulancia_oeste` | % of ambulances in West arrivals | `10.0` |
| `tiempo_verde_este` | Green light for East → West flow (Mode 2) | `5.0` |
| `tiempo_verde_oeste` | Green light for West → East flow (Mode 2) | `4.0` |
| `k1_oeste` | Quota for West → East (Mode 3) | `2` |
| `k2_este` | Quota for East → West (Mode 3) | `3` |

---

## Administration Modes

### Mode 1 – Carnage
The first vehicle to arrive enters if the bridge is empty. If there are already vehicles in the same direction, it can also enter. The opposite direction waits.

### Mode 2 – Traffic Lights
A controller thread alternates the green light with independent times per direction (`tiempo_verde_este` and `tiempo_verde_oeste`).
If it detects an ambulance at the front of the queue on red, it requests an early change and drains the current flow before the change takes effect.

### Mode 3 – Traffic Officer
An officer thread allows a fixed number of vehicles per direction (`k1_oeste` and `k2_este`) to pass before changing.
The officer changes direction when:
- The quota for the active direction is exhausted,
- There are no vehicles waiting in the active direction and no vehicles on the bridge, but there are vehicles waiting in the opposite direction,
- There is an ambulance at the front of the opposite queue.

### Ambulance Priority (all modes)
In all modes, if the first vehicle waiting to cross the bridge is an ambulance, it will be given priority passage as soon as possible.

---

## Thread Design

| Thread                | Function             | Quantity       |
|-----------------------|----------------------|----------------|
| East Generator        | `Generador_Hilo`     | 1              |
| West Generator        | `Generador_Hilo`     | 1              |
| Vehicle               | `Vehiculo_Hilo`      | 1 per vehicle  |
| Traffic Light (Mode 2)| `Semaforo_Hilo`      | 1              |
| Officer (Mode 3)      | `Oficial_Hilo`       | 1              |

Vehicle threads are created as `detached` and freed upon completion of their crossing.

---

## Synchronization

- `pthread_mutex_t mutex` — protects all shared bridge state.
- `pthread_cond_t cond_este` — wakes up East-side vehicles when it's their turn.
- `pthread_cond_t cond_oeste` — wakes up West-side vehicles when it's their turn.
- `pthread_cond_t cond_controlador` — notifies the controller (modes 2/3) when a vehicle enters or exits the bridge.
- `pthread_cond_t cond_salida_este` and `cond_salida_oeste` — serialize exit order per direction.

## Output and Results

- Each event is printed with relative simulation time (`[t=...s]`).
- Messages are emitted in Spanish and English.
- When the configured time ends, new arrivals are stopped and the bridge is drained before closure.
- A final summary is printed with the total number of vehicles crossed, on the bridge, and waiting per side.

## Useful Makefile Targets

```bash
make                 # compile
make test            # run with bridge.conf
make test_semaforo   # run forcing mode 2
make test_oficial    # run forcing mode 3
make clean           # clean compiled files
```

---

## Cleanup

```bash
make clean
```

