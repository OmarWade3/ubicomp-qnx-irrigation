CC = qcc -Vgcc_ntox86_64
CFLAGS = -Iinclude -Wall -O1

all: sensor_node broker telemetry_client

sensor_node: src/sensor_node.c src/actuator.c src/stress.c include/shared.h include/common.h
	$(CC) $(CFLAGS) -o $@ src/sensor_node.c src/actuator.c src/stress.c

broker: src/broker.c include/common.h
	$(CC) $(CFLAGS) -o $@ src/broker.c

telemetry_client: src/telemetry_client.c include/common.h
	$(CC) $(CFLAGS) -o $@ src/telemetry_client.c -lsocket