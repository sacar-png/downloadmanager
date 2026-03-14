// Simple Concurrent File Server in C
// Compile with: gcc server.c -o server -lpthread
// Run: ./server <port> (e.g., ./server 8080)
// Serves files from current directory. Handles multiple clients with threads.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <arpa/inet.h>
#include <fcntl.h>

#define BUFFER_SIZE 1024

void *handle_client(void *client_socket_ptr) {
    int client_socket = *(int *)client_socket_ptr;
    free(client_socket_ptr);

    char buffer[BUFFER_SIZE];
    char filename[BUFFER_SIZE];
    int filename_len = 0;

    // Receive filename until \n
    while (1) {
        int bytes = recv(client_socket, buffer, BUFFER_SIZE, 0);
        if (bytes <= 0) {
            close(client_socket);
            return NULL;
        }
        for (int i = 0; i < bytes; i++) {
            if (buffer[i] == '\n') {
                filename[filename_len] = '\0';
                goto got_filename;
            }
            filename[filename_len++] = buffer[i];
            if (filename_len >= BUFFER_SIZE - 1) {
                close(client_socket);
                return NULL; // Too long
            }
        }
    }
got_filename:

    // Open file
    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        close(client_socket);
        return NULL;
    }

    // Get file size
    off_t file_size = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);

    // Send size (uint64_t in network byte order)
    uint64_t net_size = htobe64((uint64_t)file_size);
    send(client_socket, &net_size, sizeof(uint64_t), 0);

    // Send file contents
    while (1) {
        int bytes = read(fd, buffer, BUFFER_SIZE);
        if (bytes <= 0) break;
        send(client_socket, buffer, bytes, 0);
    }

    close(fd);
    close(client_socket);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        exit(1);
    }

    int port = atoi(argv[1]);
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("socket");
        exit(1);
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        exit(1);
    }

    if (listen(server_socket, 5) < 0) {
        perror("listen");
        exit(1);
    }

    printf("Server listening on port %d\n", port);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_len);
        if (client_socket < 0) {
            perror("accept");
            continue;
        }

        int *client_ptr = malloc(sizeof(int));
        *client_ptr = client_socket;
        pthread_t thread;
        pthread_create(&thread, NULL, handle_client, client_ptr);
        pthread_detach(thread);
    }

    close(server_socket);
    return 0;
}