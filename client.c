#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define HOST "127.0.0.1"
#define BUFFER_SIZE 1024

// conect

int conectar() {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, HOST, &addr.sin_addr);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(fd);
        return -1;
    }
    return fd;
}

char *enviar_comando(const char *comando) {
    int fd = conectar();
    if (fd < 0) return NULL;

    send(fd, comando, strlen(comando), 0);
    send(fd, "\n", 1, 0);

    static char respuesta[BUFFER_SIZE];
    memset(respuesta, 0, BUFFER_SIZE);
    recv(fd, respuesta, BUFFER_SIZE - 1, 0);

    close(fd);
    return respuesta;
}

// "estresar"

typedef struct {
    int id_emisor;
    int id_receptor;
    char mensaje[256];
    int numero;
} DatosEstresar;

void *hilo_estresar(void *arg) {
    DatosEstresar *d = (DatosEstresar *)arg;
    char comando[BUFFER_SIZE];
    snprintf(comando, BUFFER_SIZE, "ENVIAR_MENSAJE %d,%d,%s (peticion %d)",
        d->id_emisor, d->id_receptor, d->mensaje, d->numero);

    char *resp = enviar_comando(comando);
    printf("[ESTRESAR #%d] %s\n", d->numero, resp ? resp : "Sin respuesta");
    free(d);
    return NULL;
}

void hacer_estresar(int n, int id_emisor, int id_receptor, const char *mensaje) {
    pthread_t hilos[n];
    for (int i = 0; i < n; i++) {
        DatosEstresar *d = malloc(sizeof(DatosEstresar));
        d->id_emisor = id_emisor;
        d->id_receptor = id_receptor;
        d->numero = i + 1;
        strncpy(d->mensaje, mensaje, 255);
        pthread_create(&hilos[i], NULL, hilo_estresar, d);
    }
    for (int i = 0; i < n; i++) {
        pthread_join(hilos[i], NULL);
    }
    printf("[ESTRESAR] Completadas %d peticiones\n", n);
}

// menu

void menu_crear_cliente() {
    char nombre[50], apellidos[50], dpi[20], domicilio[100];
    char tel_movil[15], tel_residencial[15], correo[50];

    printf("Nombre: "); scanf("%49s", nombre);
    printf("Apellidos: "); scanf("%49s", apellidos);
    printf("DPI: "); scanf("%19s", dpi);
    printf("Domicilio: "); scanf(" %99[^\n]", domicilio);
    printf("Tel movil: "); scanf("%14s", tel_movil);
    printf("Tel residencial: "); scanf("%14s", tel_residencial);
    printf("Correo: "); scanf("%49s", correo);

    char comando[BUFFER_SIZE];
    snprintf(comando, BUFFER_SIZE, "CREAR_CLIENTE %s,%s,%s,%s,%s,%s,%s",
        nombre, apellidos, dpi, domicilio, tel_movil, tel_residencial, correo);

    char *resp = enviar_comando(comando);
    printf("Respuesta: %s\n", resp ? resp : "Sin respuesta");
}

void menu_enviar_mensaje() {
    int id_emisor, id_receptor;
    char mensaje[256];

    printf("ID emisor: "); scanf("%d", &id_emisor);
    printf("ID receptor: "); scanf("%d", &id_receptor);
    printf("Mensaje: "); scanf(" %255[^\n]", mensaje);

    char comando[BUFFER_SIZE];
    snprintf(comando, BUFFER_SIZE, "ENVIAR_MENSAJE %d,%d,%s", id_emisor, id_receptor, mensaje);

    char *resp = enviar_comando(comando);
    printf("Respuesta: %s\n", resp ? resp : "Sin respuesta");
}

void menu_obtener_mensajes() {
    int id;
    printf("ID de cliente: "); scanf("%d", &id);

    char comando[BUFFER_SIZE];
    snprintf(comando, BUFFER_SIZE, "OBTENER_MENSAJES %d", id);

    char *resp = enviar_comando(comando);
    printf("%s\n", resp ? resp : "Sin respuesta");
}

void menu_lista() {
    char codigo;
    printf("Codigo (C=clientes, M=mensajes): "); scanf(" %c", &codigo);

    char comando[BUFFER_SIZE];
    snprintf(comando, BUFFER_SIZE, "LISTA %c", codigo);

    char *resp = enviar_comando(comando);
    printf("%s\n", resp ? resp : "Sin respuesta");
}

void menu_estresar() {
    int n, id_emisor, id_receptor;
    char mensaje[256];

    printf("Numero de peticiones: "); scanf("%d", &n);
    printf("ID emisor: "); scanf("%d", &id_emisor);
    printf("ID receptor: "); scanf("%d", &id_receptor);
    printf("Mensaje: "); scanf(" %255[^\n]", mensaje);

    hacer_estresar(n, id_emisor, id_receptor, mensaje);
}

int main() {
    printf("=== CLIENTE DEL SISTEMA DE MENSAJERIA ===\n");
    printf("Conectando a %s:%d\n\n", HOST, PORT);

    int opcion;
    do {
        printf("--- MENU ---\n");
        printf("1. Crear cliente\n");
        printf("2. Enviar mensaje\n");
        printf("3. Obtener mensajes\n");
        printf("4. Listar (clientes/mensajes)\n");
        printf("5. Estresar servidor\n");
        printf("0. Salir\n");
        printf("Opcion: ");
        scanf("%d", &opcion);

        switch (opcion) {
            case 1: menu_crear_cliente(); break;
            case 2: menu_enviar_mensaje(); break;
            case 3: menu_obtener_mensajes(); break;
            case 4: menu_lista(); break;
            case 5: menu_estresar(); break;
            case 0: printf("Saliendo...\n"); break;
            default: printf("Opcion invalida\n");
        }
        printf("\n");
    } while (opcion != 0);

    return 0;
}