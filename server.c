#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 1024
#define MAX_CLIENTES 100
#define MAX_MENSAJES 1000

// estreuct

typedef struct {
    int id;
    char nombre[50];
    char apellidos[50];
    char dpi[20];
    char domicilio[100];
    char tel_movil[15];
    char tel_residencial[15];
    char correo[50];
} Cliente;

typedef struct {
    int id;
    int id_emisor;
    int id_receptor;
    char mensaje[256];
} Mensaje;

// variables general 

Cliente clientes[MAX_CLIENTES];
int num_clientes = 0;

Mensaje mensajes[MAX_MENSAJES];
int num_mensajes = 0;

int siguiente_id_cliente = 1;
int siguiente_id_mensaje = 1;

pthread_mutex_t mutex_clientes = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_mensajes = PTHREAD_MUTEX_INITIALIZER;

// respaldo 

void respaldar_datos() {
    // Respaldar clientes
    FILE *f = fopen("clientes.dat", "w");
    if (f) {
        pthread_mutex_lock(&mutex_clientes);
        for (int i = 0; i < num_clientes; i++) {
            fprintf(f, "%d|%s|%s|%s|%s|%s|%s|%s\n",
                clientes[i].id,
                clientes[i].nombre,
                clientes[i].apellidos,
                clientes[i].dpi,
                clientes[i].domicilio,
                clientes[i].tel_movil,
                clientes[i].tel_residencial,
                clientes[i].correo);
        }
        pthread_mutex_unlock(&mutex_clientes);
        fclose(f);
    }

    // respalda mensajes
    f = fopen("mensajes.dat", "w");
    if (f) {
        pthread_mutex_lock(&mutex_mensajes);
        for (int i = 0; i < num_mensajes; i++) {
            fprintf(f, "%d|%d|%d|%s\n",
                mensajes[i].id,
                mensajes[i].id_emisor,
                mensajes[i].id_receptor,
                mensajes[i].mensaje);
        }
        pthread_mutex_unlock(&mutex_mensajes);
        fclose(f);
    }
}

void cargar_datos() {
    // carga los clientes
    FILE *f = fopen("clientes.dat", "r");
    if (f) {
        while (fscanf(f, "%d|%49[^|]|%49[^|]|%19[^|]|%99[^|]|%14[^|]|%14[^|]|%49[^\n]\n",
            &clientes[num_clientes].id,
            clientes[num_clientes].nombre,
            clientes[num_clientes].apellidos,
            clientes[num_clientes].dpi,
            clientes[num_clientes].domicilio,
            clientes[num_clientes].tel_movil,
            clientes[num_clientes].tel_residencial,
            clientes[num_clientes].correo) == 8) {
            if (clientes[num_clientes].id >= siguiente_id_cliente)
                siguiente_id_cliente = clientes[num_clientes].id + 1;
            num_clientes++;
        }
        fclose(f);
    }

    // carga mensajes
    f = fopen("mensajes.dat", "r");
    if (f) {
        while (fscanf(f, "%d|%d|%d|%255[^\n]\n",
            &mensajes[num_mensajes].id,
            &mensajes[num_mensajes].id_emisor,
            &mensajes[num_mensajes].id_receptor,
            mensajes[num_mensajes].mensaje) == 4) {
            if (mensajes[num_mensajes].id >= siguiente_id_mensaje)
                siguiente_id_mensaje = mensajes[num_mensajes].id + 1;
            num_mensajes++;
        }
        fclose(f);
    }

    printf("[Servidor] Datos cargados: %d clientes, %d mensajes\n", num_clientes, num_mensajes);
}

// los comandos 

void cmd_crear_cliente(char *params, char *respuesta) {
    char nombre[50], apellidos[50], dpi[20], domicilio[100];
    char tel_movil[15], tel_residencial[15], correo[50];

    int parsed = sscanf(params, "%49[^,],%49[^,],%19[^,],%99[^,],%14[^,],%14[^,],%49[^\n]",
        nombre, apellidos, dpi, domicilio, tel_movil, tel_residencial, correo);

    if (parsed < 7) {
        snprintf(respuesta, BUFFER_SIZE, "ERROR: Parametros insuficientes para CREAR_CLIENTE");
        return;
    }

    pthread_mutex_lock(&mutex_clientes);

    // Verificar DPI duplicado
    for (int i = 0; i < num_clientes; i++) {
        if (strcmp(clientes[i].dpi, dpi) == 0) {
            pthread_mutex_unlock(&mutex_clientes);
            snprintf(respuesta, BUFFER_SIZE, "ERROR: Ya existe un cliente con ese DPI");
            return;
        }
    }

    if (num_clientes >= MAX_CLIENTES) {
        pthread_mutex_unlock(&mutex_clientes);
        snprintf(respuesta, BUFFER_SIZE, "ERROR: Limite de clientes alcanzado");
        return;
    }

    Cliente *c = &clientes[num_clientes];
    c->id = siguiente_id_cliente++;
    strncpy(c->nombre, nombre, 49);
    strncpy(c->apellidos, apellidos, 49);
    strncpy(c->dpi, dpi, 19);
    strncpy(c->domicilio, domicilio, 99);
    strncpy(c->tel_movil, tel_movil, 14);
    strncpy(c->tel_residencial, tel_residencial, 14);
    strncpy(c->correo, correo, 49);
    num_clientes++;

    int id_asignado = c->id;
    pthread_mutex_unlock(&mutex_clientes);

    respaldar_datos();
    snprintf(respuesta, BUFFER_SIZE, "OK: Cliente creado con ID=%d", id_asignado);
}

void cmd_enviar_mensaje(char *params, char *respuesta) {
    int id_emisor, id_receptor;
    char mensaje[256];

    if (sscanf(params, "%d,%d,%255[^\n]", &id_emisor, &id_receptor, mensaje) < 3) {
        snprintf(respuesta, BUFFER_SIZE, "ERROR: Parametros insuficientes para ENVIAR_MENSAJE");
        return;
    }

    // verifica que existan los clientes
    pthread_mutex_lock(&mutex_clientes);
    int existe_emisor = 0, existe_receptor = 0;
    for (int i = 0; i < num_clientes; i++) {
        if (clientes[i].id == id_emisor) existe_emisor = 1;
        if (clientes[i].id == id_receptor) existe_receptor = 1;
    }
    pthread_mutex_unlock(&mutex_clientes);

    if (!existe_emisor) { snprintf(respuesta, BUFFER_SIZE, "ERROR: Emisor ID=%d no existe", id_emisor); return; }
    if (!existe_receptor) { snprintf(respuesta, BUFFER_SIZE, "ERROR: Receptor ID=%d no existe", id_receptor); return; }

    pthread_mutex_lock(&mutex_mensajes);
    if (num_mensajes >= MAX_MENSAJES) {
        pthread_mutex_unlock(&mutex_mensajes);
        snprintf(respuesta, BUFFER_SIZE, "ERROR: Limite de mensajes alcanzado");
        return;
    }

    Mensaje *m = &mensajes[num_mensajes];
    m->id = siguiente_id_mensaje++;
    m->id_emisor = id_emisor;
    m->id_receptor = id_receptor;
    strncpy(m->mensaje, mensaje, 255);
    num_mensajes++;
    pthread_mutex_unlock(&mutex_mensajes);

    respaldar_datos();
    snprintf(respuesta, BUFFER_SIZE, "OK: Mensaje enviado con ID=%d", siguiente_id_mensaje - 1);
}

void cmd_obtener_mensajes(char *params, char *respuesta) {
    int id_cliente = atoi(params);

    pthread_mutex_lock(&mutex_mensajes);
    char temp[BUFFER_SIZE];
    snprintf(respuesta, BUFFER_SIZE, "MENSAJES para cliente %d:\n", id_cliente);

    int encontrados = 0;
    for (int i = 0; i < num_mensajes; i++) {
        if (mensajes[i].id_receptor == id_cliente) {
            snprintf(temp, sizeof(temp), "  [ID=%d] De=%d: %s\n",
                mensajes[i].id, mensajes[i].id_emisor, mensajes[i].mensaje);
            strncat(respuesta, temp, BUFFER_SIZE - strlen(respuesta) - 1);
            encontrados++;
        }
    }
    pthread_mutex_unlock(&mutex_mensajes);

    if (encontrados == 0)
        snprintf(respuesta, BUFFER_SIZE, "Sin mensajes para cliente ID=%d", id_cliente);
}

void cmd_lista(char *params, char *respuesta) {
    char codigo = params[0];

    if (codigo == 'C') {
        pthread_mutex_lock(&mutex_clientes);
        snprintf(respuesta, BUFFER_SIZE, "LISTA DE CLIENTES (%d):\n", num_clientes);
        char temp[256];
        for (int i = 0; i < num_clientes; i++) {
            snprintf(temp, sizeof(temp), "  ID=%d | %s %s | DPI=%s\n",
                clientes[i].id, clientes[i].nombre,
                clientes[i].apellidos, clientes[i].dpi);
            strncat(respuesta, temp, BUFFER_SIZE - strlen(respuesta) - 1);
        }
        pthread_mutex_unlock(&mutex_clientes);
    } else if (codigo == 'M') {
        pthread_mutex_lock(&mutex_mensajes);
        snprintf(respuesta, BUFFER_SIZE, "LISTA DE MENSAJES (%d):\n", num_mensajes);
        char temp[256];
        for (int i = 0; i < num_mensajes; i++) {
            snprintf(temp, sizeof(temp), "  ID=%d | De=%d -> Para=%d | %s\n",
                mensajes[i].id, mensajes[i].id_emisor,
                mensajes[i].id_receptor, mensajes[i].mensaje);
            strncat(respuesta, temp, BUFFER_SIZE - strlen(respuesta) - 1);
        }
        pthread_mutex_unlock(&mutex_mensajes);
    } else {
        snprintf(respuesta, BUFFER_SIZE, "ERROR: Codigo invalido. Use C (clientes) o M (mensajes)");
    }
}

// hilo cleinte

typedef struct {
    int socket_fd;
    struct sockaddr_in direccion;
} DatosHilo;

void *manejar_cliente(void *arg) {
    DatosHilo *datos = (DatosHilo *)arg;
    int client_fd = datos->socket_fd;
    free(datos);

    char buffer[BUFFER_SIZE];
    char respuesta[BUFFER_SIZE];

    printf("[Hilo] Nueva conexion atendida\n");

    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int bytes = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
        if (bytes <= 0) break;

        buffer[bytes] = '\0';
        // Quitar salto de linea
        buffer[strcspn(buffer, "\n")] = '\0';

        printf("[Servidor] Recibido: %s\n", buffer);

        // Separar comando de parametros
        char comando[50] = {0};
        char params[BUFFER_SIZE] = {0};
        char *espacio = strchr(buffer, ' ');

        if (espacio) {
            strncpy(comando, buffer, espacio - buffer);
            strncpy(params, espacio + 1, BUFFER_SIZE - 1);
        } else {
            strncpy(comando, buffer, 49);
        }

        memset(respuesta, 0, BUFFER_SIZE);

        if (strcmp(comando, "CREAR_CLIENTE") == 0) {
            cmd_crear_cliente(params, respuesta);
        } else if (strcmp(comando, "ENVIAR_MENSAJE") == 0) {
            cmd_enviar_mensaje(params, respuesta);
        } else if (strcmp(comando, "OBTENER_MENSAJES") == 0) {
            cmd_obtener_mensajes(params, respuesta);
        } else if (strcmp(comando, "LISTA") == 0) {
            cmd_lista(params, respuesta);
        } else {
            snprintf(respuesta, BUFFER_SIZE, "ERROR: Comando desconocido '%s'", comando);
        }

        // Agregar newline al final
        strncat(respuesta, "\n", BUFFER_SIZE - strlen(respuesta) - 1);
        send(client_fd, respuesta, strlen(respuesta), 0);
    }

    close(client_fd);
    printf("[Hilo] Conexion cerrada\n");
    return NULL;
}

// ===================== MAIN =====================

int main() {
    cargar_datos();

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); exit(1); }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); exit(1);
    }

    listen(server_fd, 10);
    printf("[Servidor] Escuchando en puerto %d...\n", PORT);

    while (1) {
        DatosHilo *datos = malloc(sizeof(DatosHilo));
        socklen_t len = sizeof(datos->direccion);
        datos->socket_fd = accept(server_fd, (struct sockaddr *)&datos->direccion, &len);

        if (datos->socket_fd < 0) { free(datos); continue; }

        pthread_t hilo;
        pthread_create(&hilo, NULL, manejar_cliente, datos);
        pthread_detach(hilo);
    }

    close(server_fd);
    return 0;
}