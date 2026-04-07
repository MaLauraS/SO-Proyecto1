# Proyecto 1: Simulación del Puente Estrecho

**Autor:** Ma Laura Sánchez Hernández  
**Fecha:** Marzo 2026

---

## Descripción

Simulación del problema del **Puente Estrecho** usando hilos POSIX (`pthreads`).

Estado actual del proyecto:
- Simulación por tiempo configurable con cierre ordenado (se dejan terminar cruces pendientes).
- Tres modos de control: Carnage, Semáforos y Oficial de Tránsito.
- Llegadas por distribución exponencial por sentido.
- Velocidad aleatoria por sentido.
- Cruce modelado por tiempo (longitud/velocidad).

---

## Estructura del Proyecto

```
proyecto1/
├── main.c                   # Programa principal
├── config.c / config.h      # Lectura del archivo de configuración
├── bridge.c / bridge.h      # Estado del puente y sincronización lógica
├── vehicle.c / vehicle.h    # Hilos de vehículos y generadores
├── traffic_controller.c     # Modos semáforo y oficial de tránsito
├── traffic_controller.h     
├── sim_time.c / sim_time.h  # Tiempo relativo y logging sincronizado
├── bridge.conf              # Archivo de configuración de ejemplo
├── Makefile                 # Sistema de compilación
└── README.md                # Este archivo
```

---

## Instalación de Dependencias

```bash
sudo apt-get install gcc make
```

---

## Compilación

```bash
cd proyecto1/
make
```

---

## Uso

```bash
./puente <archivo_configuracion>
```

**Ejemplo:**

```bash
./puente bridge.conf
```

---

## Archivo de Configuración

El programa lee todos sus parámetros de un archivo de texto con el formato `clave = valor`. 

| Parámetro | Descripción | Ejemplo |
|---|---|---|
| `modo` | 1 = Carnage, 2 = Semáforos, 3 = Oficial | `1` |
| `longitud_puente` | Longitud del puente (m) | `25.0` |
| `duracion_simulacion` | Duración total (s) | `15.0` |
| `este_media_llegada` | Media exponencial de llegadas Este (s) | `2.5` |
| `oeste_media_llegada` | Media exponencial de llegadas Oeste (s) | `2.0` |
| `este_velocidad_min` | Velocidad mínima Este (m/s) | `8.0` |
| `este_velocidad_max` | Velocidad máxima Este (m/s) | `15.0` |
| `oeste_velocidad_min` | Velocidad mínima Oeste (m/s) | `8.0` |
| `oeste_velocidad_max` | Velocidad máxima Oeste (m/s) | `18.0` |
| `este_velocidad_promedio` | Velocidad promedio objetivo Este (m/s) | `12.0` |
| `oeste_velocidad_promedio` | Velocidad promedio objetivo Oeste (m/s) | `12.0` |
| `porcentaje_ambulancia_este` | % de ambulancias en llegadas del Este | `15.0` |
| `porcentaje_ambulancia_oeste` | % de ambulancias en llegadas del Oeste | `10.0` |
| `tiempo_verde_este` | Verde para flujo Este ~> Oeste (Modo 2) | `5.0` |
| `tiempo_verde_oeste` | Verde para flujo Oeste ~> Este (Modo 2) | `4.0` |
| `k1_oeste` | Cupo para Oeste ~> Este (Modo 3) | `2` |
| `k2_este` | Cupo para Este ~> Oeste (Modo 3) | `3` |

---

## Modos de Administración

### Modo 1 – Carnage
El primer vehículo en llegar entra si el puente está vacío. Si ya hay autos en su mismo sentido, también puede entrar. El sentido opuesto espera.

### Modo 2 – Semáforos
Un hilo controlador alterna la luz verde con tiempos independientes por sentido (`tiempo_verde_este` y `tiempo_verde_oeste`).
Si detecta una ambulancia al frente de la cola en rojo, solicita cambio anticipado y drena el flujo actual antes del cambio efectivo.

### Modo 3 – Oficial de Tránsito
Un hilo oficial permite pasar una cantidad fija de vehículos por sentido (`k1_oeste` y `k2_este`) antes de cambiar.
El oficial cambia de sentido cuando:
- Se agota el cupo del sentido activo,
- No hay vehículos esperando en el sentido activo y no hay carro en el puente, pero sí hay carros esperando en el sentido opuesto,
- Hay una ambulancia al frente de la cola opuesta.

### Prioridad de Ambulancias (todos los modos)
En todos los modos, si el primer vehı́culo que espera por el puente es una ambulancia se le dará prioridad de paso lo antes posible.

---

## Diseño de Hilos

| Hilo                  | Función              | Cantidad       |
|-----------------------|----------------------|----------------|
| Generador Este        | `Generador_Hilo`     | 1              |
| Generador Oeste       | `Generador_Hilo`     | 1              |
| Vehículo              | `Vehiculo_Hilo`      | 1 por vehículo |
| Semáforo (Modo 2)     | `Semaforo_Hilo`      | 1              |
| Oficial (Modo 3)      | `Oficial_Hilo`       | 1              |

Los hilos de vehículos se crean como `detached` y se liberan al terminar su cruce.

---

## Sincronización

- `pthread_mutex_t mutex` — protege todo el estado compartido del puente.
- `pthread_cond_t cond_este` — despierta vehículos del lado Este cuando es su turno.
- `pthread_cond_t cond_oeste` — despierta vehículos del lado Oeste cuando es su turno.
- `pthread_cond_t cond_controlador` — notifica al controlador (modos 2/3) cuando un vehículo entra o sale del puente.
- `pthread_cond_t cond_salida_este` y `cond_salida_oeste` — serializan el orden de salida por sentido.

## Salida y Resultados

- Cada evento se imprime con tiempo relativo de simulación (`[t=...s]`).
- Los mensajes se emiten en español e inglés.
- Al finalizar el tiempo configurado, se detienen nuevas llegadas y se drena el puente antes del cierre.
- Se imprime un resumen final con total de vehículos cruzados, en puente y en espera por lado.

## Targets útiles de Makefile

```bash
make                 # compila
make test            # ejecuta con bridge.conf
make test_semaforo   # ejecuta forzando modo 2
make test_oficial    # ejecuta forzando modo 3
make clean           # limpia archivos compilados
```

---

## Limpieza

```bash
make clean
```
