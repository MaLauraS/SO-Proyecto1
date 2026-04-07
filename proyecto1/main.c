#include "config.h"
#include "bridge.h"
#include "vehicle.h"
#include "traffic_controller.h"
#include "sim_time.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>

#define printf(...) SimLog_Printf(__VA_ARGS__)

static void imprimir_uso(const char *prog) {
    fprintf(stderr, "(ES) Uso: %s [archivo_config]\n", prog);
    fprintf(stderr, "(EN) Usage: %s [config_file]\n", prog);
}

static void imprimir_banner(void) {
    printf("------------------------------------------\n");
    printf(" Simulación del Puente - Proyecto 1 \n");
    printf(" Sistemas Operativos  |  Pthreads \n");
    printf("------------------------------------------\n\n");
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);
    SimTime_Init();

    const char *archivo_cfg = (argc >= 2) ? argv[1] : "bridge.conf";

    imprimir_banner();

    // Cargar configuración
    config_t cfg;
    if (!Config_Cargar(archivo_cfg, &cfg)) {
        fprintf(stderr, "(ES) Error fatal: no se pudo cargar la configuración.\n");
        fprintf(stderr, "(EN) Fatal error: could not load configuration.\n\n");
        imprimir_uso(argv[0]);
        return EXIT_FAILURE;
    }
    Config_Imprimir(&cfg);

    // Inicializar el puente
    puente_t puente;
    Puente_Init(&puente, &cfg);

    // Crear hilo controlador (solo en modos 2 y 3)
    pthread_t hilo_controlador;
    int       controlador_activo = 0;
    args_semaforo_t *as = NULL;
    args_oficial_t  *ao = NULL;

    if (cfg.modo == MODO_SEMAFORO) {
         printf("(ES)[INICIO] Modo Semáforos iniciado (verde E~>O=%.1fs, O~>E=%.1fs)\n", cfg.tiempo_verde_este, cfg.tiempo_verde_oeste);
         printf("(EN)[START] Traffic Light mode started (green E~>W=%.1fs, W~>E=%.1fs)\n\n", cfg.tiempo_verde_este, cfg.tiempo_verde_oeste);

    } 
    else if (cfg.modo == MODO_OFICIAL) {
         printf("(ES)[INICIO] Modo Oficial de Tránsito iniciado (K1 Oeste=%d, K2 Este=%d)\n", cfg.k1_oeste, cfg.k2_este);
         printf("(EN)[START] Traffic Officer mode started (K1 West=%d, K2 East=%d)\n\n", cfg.k1_oeste, cfg.k2_este);

    } 
    else {
        printf("(ES)[INICIO] Modo Carnage iniciado\n");
        printf("(EN)[START] Carnage mode started\n\n");
    }

    // Anunciar inicio de simulación antes de arrancar controladores/generadores.
    printf("(ES)[SIM] Simulación en curso por %.1f segundos...\n", cfg.duracion_simulacion);
    printf("(EN)[SIM] Simulation running for %.1f seconds...\n\n", cfg.duracion_simulacion);

    if (cfg.modo == MODO_SEMAFORO) {
        as = (args_semaforo_t *)malloc(sizeof(args_semaforo_t));
        if (!as) {
            fprintf(stderr, "(ES) Error: malloc falló para args_semaforo_t.\n");
            fprintf(stderr, "(EN) Error: malloc failed for args_semaforo_t.\n\n");
            return EXIT_FAILURE;
        }
        as->puente = &puente;
        if (pthread_create(&hilo_controlador, NULL, Semaforo_Hilo, as) != 0) {
            fprintf(stderr, "(ES) Error: pthread_create (semáforo) falló.\n");
            fprintf(stderr, "(EN) Error: pthread_create (traffic light) failed.\n\n");
            return EXIT_FAILURE;
        }
        controlador_activo = 1;
    } 
    else if (cfg.modo == MODO_OFICIAL) {
        ao = (args_oficial_t *)malloc(sizeof(args_oficial_t));
        if (!ao) {
            fprintf(stderr, "(ES) Error: malloc falló para args_oficial_t.\n");
            fprintf(stderr, "(EN) Error: malloc failed for args_oficial_t.\n\n");
            return EXIT_FAILURE;
        }
        ao->puente = &puente;
        if (pthread_create(&hilo_controlador, NULL, Oficial_Hilo, ao) != 0) {
            fprintf(stderr, "(ES) Error: pthread_create (oficial) falló.\n");
            fprintf(stderr, "(EN) Error: pthread_create (officer) failed.\n\n");
            return EXIT_FAILURE;
        }
        controlador_activo = 1;
    }

    // Crear generadores de vehículos (uno por sentido)
    args_generador_t *gen_este  = (args_generador_t *)malloc(sizeof(args_generador_t));
    args_generador_t *gen_oeste = (args_generador_t *)malloc(sizeof(args_generador_t));
    if (!gen_este || !gen_oeste) {
        fprintf(stderr, "(ES) Error: malloc falló para generadores.\n");
        fprintf(stderr, "(EN) Error: malloc failed for generators.\n\n");
        return EXIT_FAILURE;
    }

    gen_este->direccion      = DIR_ESTE_OESTE;
    gen_este->media_llegada  = cfg.este_media_llegada;
    gen_este->vel_promedio   = cfg.este_velocidad_promedio;
    gen_este->vel_min        = cfg.este_velocidad_min;
    gen_este->vel_max        = cfg.este_velocidad_max;
    gen_este->pct_ambulancia = cfg.porcentaje_ambulancia_este;
    gen_este->puente         = &puente;

    gen_oeste->direccion      = DIR_OESTE_ESTE;
    gen_oeste->media_llegada  = cfg.oeste_media_llegada;
    gen_oeste->vel_promedio   = cfg.oeste_velocidad_promedio;
    gen_oeste->vel_min        = cfg.oeste_velocidad_min;
    gen_oeste->vel_max        = cfg.oeste_velocidad_max;
    gen_oeste->pct_ambulancia = cfg.porcentaje_ambulancia_oeste;
    gen_oeste->puente         = &puente;

    pthread_t hilo_gen_este, hilo_gen_oeste;

    if (pthread_create(&hilo_gen_este, NULL, Generador_Hilo, gen_este) != 0) {
        fprintf(stderr, "(ES) Error: pthread_create (generador Este) falló.\n");
        fprintf(stderr, "(EN) Error: pthread_create (East generator) failed.\n\n");
        return EXIT_FAILURE;
    }
    if (pthread_create(&hilo_gen_oeste, NULL, Generador_Hilo, gen_oeste) != 0) {
        fprintf(stderr, "(ES) Error: pthread_create (generador Oeste) falló.\n");
        fprintf(stderr, "(EN) Error: pthread_create (West generator) failed.\n\n");
        return EXIT_FAILURE;
    }

    struct timespec ts_fin = {
        .tv_sec  = (time_t)cfg.duracion_simulacion,
        .tv_nsec = (long)((cfg.duracion_simulacion - (time_t)cfg.duracion_simulacion) * 1e9)
    };
    nanosleep(&ts_fin, NULL);

    int total_pasaron = 0;
    int vehiculos_puente = 0;
    int espera_este = 0;
    int espera_esta_amb = 0;
    int espera_oeste = 0;
    int espera_oeste_amb = 0;
    int total_vehiculos = 0;
    

    // Cerrar llegada de nuevos vehículos (los ya creados terminan su cruce)
    printf("\n");
    printf("(ES)[SIM] Tiempo agotado. No llegarán más vehículos; finalizando cruces pendientes...\n");
    printf("(EN)[SIM] Time is over. No new vehicles will arrive; finishing pending crossings...\n\n");

    pthread_mutex_lock(&puente.mutex);
    puente.aceptando_llegadas = 0;

    // Snapshot del momento en que termina la simulación (antes del drenado). 
    total_pasaron = puente.total_cruzados;
    vehiculos_puente = puente.vehiculos_cruzando;
    espera_este = puente.cola_este.cantidad;
    espera_esta_amb = puente.cola_este.ambulancias;
    espera_oeste = puente.cola_oeste.cantidad;
    espera_oeste_amb = puente.cola_oeste.ambulancias;
    total_vehiculos = total_pasaron + espera_este + espera_oeste + espera_esta_amb + espera_oeste_amb + vehiculos_puente;

    pthread_cond_broadcast(&puente.cond_este);
    pthread_cond_broadcast(&puente.cond_oeste);
    pthread_cond_broadcast(&puente.cond_controlador);
    pthread_mutex_unlock(&puente.mutex);

    // Esperar a los generadores (los vehículos son detached y se limpian solos)
    pthread_join(hilo_gen_este,  NULL);
    pthread_join(hilo_gen_oeste, NULL);

    // Esperar a que el puente y ambas colas queden totalmente vacíos
    pthread_mutex_lock(&puente.mutex);
    while (puente.vehiculos_cruzando > 0 ||
           puente.cola_este.cantidad > 0 ||
           puente.cola_oeste.cantidad > 0) {
        pthread_cond_wait(&puente.cond_controlador, &puente.mutex);
    }
    pthread_mutex_unlock(&puente.mutex);

    // Ahora sí detener la simulación completa y cerrar controlador
    puente.simulacion_activa = 0;
    pthread_mutex_lock(&puente.mutex);
    pthread_cond_broadcast(&puente.cond_este);
    pthread_cond_broadcast(&puente.cond_oeste);
    pthread_cond_broadcast(&puente.cond_controlador);
    pthread_mutex_unlock(&puente.mutex);

    if (controlador_activo) {
        pthread_join(hilo_controlador, NULL);
    }

    // Resultados finales
    printf("\n");
    printf("---------------------------------------------------\n");
    printf("(ES) RESULTADOS FINALES\n");
    printf("(ES) - Total de vehículos que cruzaron: %-10d\n", total_pasaron); 
    printf("(ES) - Vehículos en el puente: %-10d\n", vehiculos_puente);
    printf("(ES) - Vehículos en espera en Este: %-7d (ambulancias: %d)\n", espera_este, espera_esta_amb);
    printf("(ES) - Vehículos en espera en Oeste: %-6d (ambulancias: %d)\n", espera_oeste, espera_oeste_amb);
    printf("(ES) - Total de vehículos: %-10d\n", total_vehiculos);
    printf("---------------------------------------------------\n");
    printf("(EN) FINAL RESULTS\n");
    printf("(EN) - Total vehicles that crossed: %-10d\n", total_pasaron);
    printf("(EN) - Vehicles on the bridge: %-10d\n", vehiculos_puente);
    printf("(EN) - Vehicles waiting at East: %-10d (ambulances: %d)\n", espera_este, espera_esta_amb);
    printf("(EN) - Vehicles waiting at West: %-10d (ambulances: %d)\n", espera_oeste, espera_oeste_amb);
    printf("(EN) - Total vehicles: %-10d\n", total_vehiculos);
    printf("---------------------------------------------------\n");

    // Liberar recursos
    Puente_Destruir(&puente);
    free(gen_este);
    free(gen_oeste);

    return EXIT_SUCCESS;
}
