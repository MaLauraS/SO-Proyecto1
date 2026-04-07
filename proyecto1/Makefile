# Makefile – Proyecto 2: Simulación del Puente Estrecho

CC      = gcc
CFLAGS  = -Wall -Wextra -g -pthread
LDFLAGS = -pthread -lm

TARGET  = puente
SRCS    = main.c config.c bridge.c vehicle.c traffic_controller.c sim_time.c
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# Dependencias de cabeceras
main.o:               main.c config.h bridge.h vehicle.h traffic_controller.h sim_time.h
config.o:             config.c config.h
bridge.o:             bridge.c bridge.h config.h sim_time.h
vehicle.o:            vehicle.c vehicle.h bridge.h config.h sim_time.h
traffic_controller.o: traffic_controller.c traffic_controller.h bridge.h sim_time.h
sim_time.o:           sim_time.c sim_time.h

# Prueba rápida con el archivo de configuración de ejemplo
test: $(TARGET)
	./$(TARGET) bridge.conf

# Prueba con modo semáforos (modifica bridge.conf temporalmente)
test_semaforo: $(TARGET)
	sed 's/^modo = .*/modo = 2/' bridge.conf > /tmp/bridge_sem.conf
	./$(TARGET) /tmp/bridge_sem.conf

# Prueba con modo oficial (modifica bridge.conf temporalmente)
test_oficial: $(TARGET)
	sed 's/^modo = .*/modo = 3/' bridge.conf > /tmp/bridge_of.conf
	./$(TARGET) /tmp/bridge_of.conf

clean:
	rm -f $(TARGET) $(OBJS)

.PHONY: all test test_semaforo test_oficial clean
