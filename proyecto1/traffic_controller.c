#include "traffic_controller.h"
#include "bridge.h"
#include "sim_time.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <stdint.h>

#define printf(...) SimLog_Printf(__VA_ARGS__)

// Función auxiliar: duerme los segundos indicados
static void dormir_segundos(double segundos) {
    if (segundos <= 0.0) return;
    struct timespec ts = {
        .tv_sec = (time_t)segundos,
        .tv_nsec = (long)((segundos - (time_t)segundos) * 1e9)
    };
    nanosleep(&ts, NULL);
}

static int simulacion_terminada(const puente_t *p) {
    return (!p->aceptando_llegadas &&
        p->vehiculos_cruzando == 0 &&
        p->cola_este.cantidad == 0 &&
        p->cola_oeste.cantidad == 0);
}

// Modo 2: Semáforos
// El semáforo alterna la dirección cada `tiempo_verde` segundos.
// Si detecta una ambulancia en el lado que está en rojo, cambia inmediatamente la luz

void *Semaforo_Hilo(void *arg) {
    args_semaforo_t *a = (args_semaforo_t *)arg;
    puente_t *p = a->puente;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self();

    // Dirección inicial aleatoria.
    direccion_t sentido_verde = (rand_r(&seed) % 2 == 0) ? DIR_ESTE_OESTE : DIR_OESTE_ESTE;

    // Anunciar estado inicial antes de que lleguen vehículos.
    pthread_mutex_lock(&p->mutex);
    p->direccion_actual = sentido_verde;
    p->lado_controlador = sentido_verde;
    double verde_inicial = (sentido_verde == DIR_ESTE_OESTE) ? p->cfg->tiempo_verde_este : p->cfg->tiempo_verde_oeste;
    direccion_t sentido_rojo_inicial = (sentido_verde == DIR_ESTE_OESTE) ? DIR_OESTE_ESTE : DIR_ESTE_OESTE;
    printf("(ES)[SEMÁFORO] Verde: %s | Rojo: %s (%.1f s)\n",
    Direccion_Nombre(sentido_verde), Direccion_Nombre(sentido_rojo_inicial), verde_inicial);
    printf("(EN)[TRAFFIC LIGHT] Green: %s | Red: %s (%.1f s)\n",
    Direccion_Nombre(sentido_verde), Direccion_Nombre(sentido_rojo_inicial), verde_inicial);
    printf("---------------------------------------------------\n");
    direccion_t ultimo_sentido_anunciado = sentido_verde;
    pthread_mutex_unlock(&p->mutex);

    while (1) {
        pthread_mutex_lock(&p->mutex);
        int terminar = (!p->aceptando_llegadas &&
                        p->vehiculos_cruzando == 0 &&
                        p->cola_este.cantidad == 0 &&
                        p->cola_oeste.cantidad == 0);
        int sin_trafico = (p->vehiculos_cruzando == 0 &&
                           p->cola_este.cantidad == 0 &&
                           p->cola_oeste.cantidad == 0);
        pthread_mutex_unlock(&p->mutex);

        if (terminar) break;

        // Si no hay tráfico aún, no alternar ni anunciar cambios de luz.
        if (sin_trafico) {
            dormir_segundos(0.1);
            continue;
        }

         // Asignar dirección al puente (verde para un lado, rojo para el otro)
        pthread_mutex_lock(&p->mutex);
        p->direccion_actual = sentido_verde;
        p->lado_controlador = sentido_verde;
        double verde = (sentido_verde == DIR_ESTE_OESTE) ? p->cfg->tiempo_verde_este : p->cfg->tiempo_verde_oeste;

        pthread_cond_broadcast(&p->cond_este);
        pthread_cond_broadcast(&p->cond_oeste);
        pthread_mutex_unlock(&p->mutex);

        // Esperar el tiempo de verde, revisando ambulancias
        double transcurrido = 0.0;
        double intervalo    = 0.2; // resolución de revisión (segundos)
        int cambio_anticipado = 0;

        while (transcurrido < verde) {
            dormir_segundos(intervalo);
            transcurrido += intervalo;

            // Revisar salida temprana y prioridad de ambulancia.
            pthread_mutex_lock(&p->mutex);

            int terminar_ahora = (!p->aceptando_llegadas &&
                                  p->vehiculos_cruzando == 0 &&
                                  p->cola_este.cantidad == 0 &&
                                  p->cola_oeste.cantidad == 0);
            if (terminar_ahora) {
                pthread_mutex_unlock(&p->mutex);
                return NULL;
            }

            // Prioridad de ambulancia: si hay ambulancia esperando en el
            // sentido en rojo, pasar al rojo inmediatamente.
            cola_espera_t *cola_roja =
                (sentido_verde == DIR_ESTE_OESTE) ? &p->cola_oeste : &p->cola_este;

            if (primero_es_ambulancia(cola_roja)) {
                printf("(ES)[SEMÁFORO] Ambulancia detectada. Cambiando luz.\n");
                printf("(EN)[TRAFFIC LIGHT] Ambulance detected. Switching light.\n");
                printf("---------------------------------------------------\n");
                cambio_anticipado = 1;
                pthread_mutex_unlock(&p->mutex);
                break;
            }
            pthread_mutex_unlock(&p->mutex);
        }

        // Cambiar de fase del semáforo manteniendo siempre un lado en verde.
        pthread_mutex_lock(&p->mutex);

        // Si ya terminó la simulación y no quedan pendientes, salir sin cambiar de luz.
        int terminar_semaforo = (!p->aceptando_llegadas &&
                                   p->vehiculos_cruzando == 0 &&
                                   p->cola_este.cantidad == 0 &&
                                   p->cola_oeste.cantidad == 0);
        if (terminar_semaforo) {
            pthread_mutex_unlock(&p->mutex);
            break;
        }

        (void)cambio_anticipado;
        direccion_t proximo_verde = (sentido_verde == DIR_ESTE_OESTE) ? DIR_OESTE_ESTE : DIR_ESTE_OESTE;

        // La luz cambia de inmediato al lado opuesto.
        p->lado_controlador = proximo_verde;
        if (proximo_verde != ultimo_sentido_anunciado) {
            double verde_nuevo = (proximo_verde == DIR_ESTE_OESTE) ? p->cfg->tiempo_verde_este : p->cfg->tiempo_verde_oeste;
            direccion_t sentido_rojo = (proximo_verde == DIR_ESTE_OESTE) ? DIR_OESTE_ESTE : DIR_ESTE_OESTE;
            printf("(ES)[SEMÁFORO] Verde: %s | Rojo: %s (%.1f s)\n",
            Direccion_Nombre(proximo_verde), Direccion_Nombre(sentido_rojo), verde_nuevo);
            printf("(EN)[TRAFFIC LIGHT] Green: %s | Red: %s (%.1f s)\n",
            Direccion_Nombre(proximo_verde), Direccion_Nombre(sentido_rojo), verde_nuevo);
            printf("---------------------------------------------------\n");
            ultimo_sentido_anunciado = proximo_verde;
        }

        // Se drena el flujo anterior: direccion_actual se mantiene hasta vaciar.
        pthread_cond_broadcast(&p->cond_este);
        pthread_cond_broadcast(&p->cond_oeste);
        while (p->vehiculos_cruzando > 0) {
            pthread_cond_wait(&p->cond_controlador, &p->mutex);
        }

        sentido_verde = proximo_verde;
        p->direccion_actual = sentido_verde;
        p->lado_controlador = sentido_verde;
        pthread_cond_broadcast(&p->cond_este);
        pthread_cond_broadcast(&p->cond_oeste);
        pthread_mutex_unlock(&p->mutex);
    }

    return NULL;
}


// Modo 3: Oficial de tránsito
// El oficial deja pasar K1 autos en una dirección y luego K2 en la otra.
// Si el cupo (Ki) se agota o no quedan autos en la dirección actual pero
// sí en la otra, cede el paso.
// Ambulancia al frente de la cola en rojo → cambio inmediato.

void *Oficial_Hilo(void *arg) {
    args_oficial_t *a = (args_oficial_t *)arg;
    puente_t *p = a->puente;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self();

    // Dirección inicial aleatoria.
    direccion_t sentido_actual = (rand_r(&seed) % 2 == 0) ? DIR_ESTE_OESTE : DIR_OESTE_ESTE;
    int k_actual = (sentido_actual == DIR_ESTE_OESTE) ? p->cfg->k2_este : p->cfg->k1_oeste;

    pthread_mutex_lock(&p->mutex);
    p->direccion_actual = sentido_actual;
    p->lado_controlador = sentido_actual;
    p->cuota_actual = k_actual;
    p->entradas_fase = 0;

    printf("(ES)[OFICIAL] Lado inicial autorizado: %s (K=%d)\n",
           Direccion_Nombre(sentido_actual), k_actual);
    printf("(EN)[OFFICER] Initial authorized side: %s (K=%d)\n",
           Direccion_Nombre(sentido_actual), k_actual);
    printf("---------------------------------------------------\n");
    pthread_cond_broadcast(&p->cond_este);
    pthread_cond_broadcast(&p->cond_oeste);

    while (1) {
        int terminar = simulacion_terminada(p);
        if (terminar){
            break;
        } 

        // Dice cuál dirección tiene vehículos esperando
        cola_espera_t *cola_act = (sentido_actual == DIR_ESTE_OESTE) ? &p->cola_este : &p->cola_oeste;
        cola_espera_t *cola_op  = (sentido_actual == DIR_ESTE_OESTE) ? &p->cola_oeste : &p->cola_este;

        int hay_act = (cola_act->cantidad > 0);
        int hay_op  = (cola_op->cantidad > 0);
        int amb_op  = primero_es_ambulancia(cola_op);
        int cuota_agotada = (p->cuota_actual > 0 && p->entradas_fase >= p->cuota_actual);
        int cambiar = 0;

        // Prioridad de ambulancia: si hay ambulancia esperando cambia inmediatamente.
        if (amb_op) {
            printf("(ES)[OFICIAL] Ambulancia al frente en el sentido opuesto. Preparando cambio.\n");
            printf("(EN)[OFFICER] Ambulance at the front of the opposite side. Preparing switch.\n");
            printf("---------------------------------------------------\n");
            cambiar = 1;
        }
        // Si se agotó la cuota, cambiar de sentido.
        else if (cuota_agotada && hay_op) {
            cambiar = 1;
        }
        // Si no quedan vehículos en el sentido actual pero sí en el opuesto, ceder el paso.
        else if (!hay_act && p->vehiculos_cruzando == 0 && hay_op) {
            printf("(ES)[OFICIAL] Sin vehículos en %s, cediendo al otro sentido.\n",
                   Direccion_Nombre(sentido_actual));
            printf("(EN)[OFFICER] No vehicles in %s, yielding to opposite side.\n",
                   Direccion_Nombre(sentido_actual));
            printf("---------------------------------------------------\n");
            cambiar = 1;
        }

        if (cambiar) {
            p->lado_controlador = DIR_NINGUNA;
            pthread_cond_broadcast(&p->cond_este);
            pthread_cond_broadcast(&p->cond_oeste);

            while (p->vehiculos_cruzando > 0) {
                pthread_cond_wait(&p->cond_controlador, &p->mutex);

                int terminar_drenado = simulacion_terminada(p);
                if (terminar_drenado) {
                    pthread_mutex_unlock(&p->mutex);
                    return NULL;
                }
            }

            /// Cambia de sentido
            if (sentido_actual == DIR_ESTE_OESTE) {
                sentido_actual = DIR_OESTE_ESTE;
                k_actual = p->cfg->k1_oeste;
            }
            else {
                sentido_actual = DIR_ESTE_OESTE;
                k_actual = p->cfg->k2_este;
            }

            p->direccion_actual = sentido_actual;
            p->lado_controlador = sentido_actual;
            p->cuota_actual = k_actual;
            p->entradas_fase = 0;
            printf("(ES)[OFICIAL] Nuevo sentido autorizado: %s (K=%d)\n",
                Direccion_Nombre(sentido_actual), k_actual);
            printf("(EN)[OFFICER] New authorized direction: %s (K=%d)\n",
                Direccion_Nombre(sentido_actual), k_actual);
            printf("---------------------------------------------------\n");
            pthread_cond_broadcast(&p->cond_este);
            pthread_cond_broadcast(&p->cond_oeste);


        }
        
        if (p->aceptando_llegadas || p->vehiculos_cruzando > 0) {
            pthread_cond_wait(&p->cond_controlador, &p->mutex);
        }
        else {
            pthread_mutex_unlock(&p->mutex);
            dormir_segundos(0.01);
            pthread_mutex_lock(&p->mutex);
        }
    }

    pthread_mutex_unlock(&p->mutex);
    return NULL;
}
