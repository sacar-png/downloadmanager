// Simple File Downloader (Client) in C
// Compile with: gcc client.c -o client
// Run: ./client <server_ip> <port> <remote_filename> <local_filename>
// e.g., ./client 127.0.0.1 8080 example.txt downloaded.txt

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <stdint.h>
#include <arpa/inet.h>
#include <fcntl.h>

#define BUFFER_SIZE 1024

int main(int argc, char *argv[]) {
    if (argc < 5) {
        fprintf(stderr, "Usage: %s <server_ip> <port> <remote_filename> <local_filename>\n", argv[0]);
        exit(1);
    }

    char *server_ip = argv[1];
    int port = atoi(argv[2]);
    char *remote_filename = argv[3];
    char *local_filename = argv[4];

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        exit(1);
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, server_ip, &server_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        exit(1);
    }

    // Send filename + \n
    send(sock, remote_filename, strlen(remote_filename), 0);
    send(sock, "\n", 1, 0);

    // Receive size
    uint64_t net_size;
    if (recv(sock, &net_size, sizeof(uint64_t), 0) != sizeof(uint64_t)) {
        perror("recv size");
        close(sock);
        exit(1);
    }
    uint64_t file_size = be64toh(net_size);

    // Open local file
    int fd = open(local_filename, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        perror("open local");
        close(sock);
        exit(1);
    }

    // Receive data
    char buffer[BUFFER_SIZE];
    uint64_t received = 0;
    while (received < file_size) {
        int bytes = recv(sock, buffer, BUFFER_SIZE, 0);
        if (bytes <= 0) break;
        write(fd, buffer, bytes);
        received += bytes;
    }

    close(fd);
    close(sock);

    if (received == file_size) {
        printf("Downloaded %s to %s (%llu bytes)\n", remote_filename, local_filename, file_size);
    } else {
        printf("Download incomplete: %llu / %llu bytes\n", received, file_size);
    }

    return 0;
}