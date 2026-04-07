#include "vehicle.h"
#include "sim_time.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <math.h>
#include <time.h>
#include <pthread.h>

#define printf(...) SimLog_Printf(__VA_ARGS__)

static pthread_mutex_t mutex_rand = PTHREAD_MUTEX_INITIALIZER;
static unsigned int seed_rand = 0;

static void inicializar_rand(void) {
    pthread_mutex_lock(&mutex_rand);
    if (seed_rand == 0) seed_rand = (unsigned int)time(NULL);
    pthread_mutex_unlock(&mutex_rand);
}

static double uniforme(void) {
    double v;
    pthread_mutex_lock(&mutex_rand);
    v = (double)rand_r(&seed_rand) / ((double)RAND_MAX + 1.0);
    pthread_mutex_unlock(&mutex_rand);
    return v;
}

static void dormir_segundos(double segundos) {
    if (segundos <= 0.0) return;
    struct timespec ts;
    ts.tv_sec = (time_t)segundos;
    ts.tv_nsec = (long)((segundos - (double)ts.tv_sec) * 1e9);
    nanosleep(&ts, NULL);
}

double Distribucion_Exponencial(double media) {
    double r;
    inicializar_rand();
    r = uniforme();
    return -media * log(1.0 - r);
}

double Velocidad_Aleatoria(double min, double max, double promedio) {
    double u, a, b, c, fc;

    inicializar_rand();
    if (max <= min) return min;

    a = min;
    b = max;
    c = 3.0 * promedio - a - b;
    if (c < a) c = a;
    if (c > b) c = b;

    u = uniforme();
    fc = (c - a) / (b - a);
    if (u < fc) {
        return a + sqrt(u * (b - a) * (c - a));
    }
    return b - sqrt((1.0 - u) * (b - a) * (b - c));
}

void *Vehiculo_Hilo(void *arg) {
    double tiempo_cruce;
    uint64_t orden_entrada;
    args_vehiculo_t *a = (args_vehiculo_t *)arg;
    puente_t *p = a->puente;

    orden_entrada = Puente_EntrarVehiculo(p, a->id, a->es_ambulancia, a->direccion);
    tiempo_cruce = p->cfg->longitud_puente / a->velocidad;
    if (tiempo_cruce < 0.001) tiempo_cruce = 0.001;
    dormir_segundos(tiempo_cruce);

    Puente_SalirVehiculo(p, a->id, a->es_ambulancia, a->direccion, orden_entrada);
    free(a);
    return NULL;
}

void *Generador_Hilo(void *arg) {
    args_generador_t *g = (args_generador_t *)arg;
    static int contador_autos = 0;
    static int contador_ambulancias = 0;
    static pthread_mutex_t mutex_num = PTHREAD_MUTEX_INITIALIZER;

    while (g->puente->aceptando_llegadas) {
        pthread_t tid;
        int es_ambulancia;
        int id;
        args_vehiculo_t *av;
        double espera = Distribucion_Exponencial(g->media_llegada);

        dormir_segundos(espera);
        if (!g->puente->aceptando_llegadas) break;

        inicializar_rand();
        es_ambulancia = (uniforme() * 100.0 < g->pct_ambulancia) ? 1 : 0;

        pthread_mutex_lock(&mutex_num);
        if (es_ambulancia) id = ++contador_ambulancias;
        else id = ++contador_autos;
        pthread_mutex_unlock(&mutex_num);

        av = (args_vehiculo_t *)malloc(sizeof(args_vehiculo_t));
        if (!av) {
            fprintf(stderr, "(ES) Error: sin memoria para args_vehiculo_t\n");
            fprintf(stderr, "(EN) Error: out of memory for args_vehiculo_t\n\n");
            continue;
        }

        av->id = id;
        av->es_ambulancia = es_ambulancia;
        av->direccion = g->direccion;
        av->velocidad = Velocidad_Aleatoria(g->vel_min, g->vel_max, g->vel_promedio);
        av->puente = g->puente;

        printf("(ES)[LLEGADA] %s #%d llega al lado %s (vel: %.2f m/s)\n",
               es_ambulancia ? "Ambulancia" : "Auto",
               id,
               Direccion_Nombre(g->direccion),
               av->velocidad);
        printf("(EN)[ARRIVAL] %s #%d arrives at side %s (speed: %.2f m/s)\n",
               es_ambulancia ? "Ambulance" : "Car",
               id,
               Direccion_Nombre(g->direccion),
               av->velocidad);
        printf("---------------------------------------------------\n");

        if (pthread_create(&tid, NULL, Vehiculo_Hilo, av) != 0) {
            fprintf(stderr, "(ES) Error: no se pudo crear hilo de vehículo #%d\n", id);
            fprintf(stderr, "(EN) Error: could not create vehicle thread #%d\n\n", id);
            free(av);
            continue;
        }
        pthread_detach(tid);
    }

    return NULL;
}
