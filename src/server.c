#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <pthread.h>

#include "common.h"

// size_t: unsigned int, used for count of bytes
// ssize_t: signed int, used for count of bytes + error indicator

static Client *client_arr[MAXIMUM_CLIENTS];
pthread_mutex_t mutex_client = PTHREAD_MUTEX_INITIALIZER; // lock client_arr

static int add_client(Client *client_ptr){
    int ret = -1;
    pthread_mutex_lock(&mutex_client);
    for(int i = 0; i < MAXIMUM_CLIENTS; i++){
        if(client_arr[i] != NULL){
            continue;
        }
        client_arr[i] = client_ptr;
        ret = 0;
        break;
    }

    pthread_mutex_unlock(&mutex_client);
    return ret;
}

static int remove_client(Client *client_ptr){
    int ret = -1;

    pthread_mutex_lock(&mutex_client);
    for(int i = 0; i < MAXIMUM_CLIENTS; i++){
        if (client_arr[i] != client_ptr){
            continue;
        }
        client_arr[i] = NULL;
        ret = 0;
        break; // Stop immediately after assignt client_ptr
    }

    pthread_mutex_unlock(&mutex_client);
    return ret;
}

static int send_all(int fd, const char *buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(fd, buf + total, len - total, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

static void broadcast_message(const char *msg, size_t len, int except_fd){
    pthread_mutex_lock(&mutex_client);

    for(int i = 0; i < MAXIMUM_CLIENTS; i++){
        if (client_arr[i] == NULL || client_arr[i]->fd == except_fd){
            continue;
        }
        if (send_all(client_arr[i]->fd, msg, len) < 0){
            perror("broadcast send_all");
        }
    }

    pthread_mutex_unlock(&mutex_client);
}

static void *handle_client(void* client_args) {
    Client * client_ptr = (Client*)client_args;
    int client_fd = client_ptr->fd;
    in_port_t client_port = client_ptr->addr.sin_port;

    char buf[BUF_SIZE];

    while (1) {
        ssize_t n = recv(client_fd, buf, sizeof(buf), 0);
        if (n > 0) {
            char nick[NAME_LENGTH];

            pthread_mutex_lock(&mutex_client);
            (void)snprintf(nick, sizeof(nick), "%s", client_ptr->nickname);
            pthread_mutex_unlock(&mutex_client);

            char broadcast_msg[NAME_LENGTH + BUF_SIZE + 16]; // Combine nickname + message
            int msg_len = snprintf(broadcast_msg, sizeof(broadcast_msg), "[%s] %.*s", nick, (int)n,buf);

            printf("[%s - port: %d]Server received: %.*s\n", nick, client_port, (int)n,buf);
            if (msg_len > 0){
                broadcast_message(broadcast_msg, msg_len, client_fd);
            }
            /*
            if (send_all(client_fd, buf, (size_t)n) < 0) {
                perror("send_all");
                break;
            }
            */
            
        } else if (n == 0) {
            printf("Client disconnected.\n");
            break;
        } else {
            if (errno == EINTR) {
                continue;
            }
            perror("recv");
            break;
        }
    }
    remove_client(client_ptr);
    close(client_fd);
    free(client_ptr);
    return NULL;
}

int main(void) {
    int server_fd;
    struct sockaddr_in server_addr;
    int opt = 1;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_fd);
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(DEFAULT_PORT);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_fd);
        return EXIT_FAILURE;
    }

    if (listen(server_fd, BACKLOG) < 0) {
        perror("listen");
        close(server_fd);
        return EXIT_FAILURE;
    }

    printf("Server is listening on port: %d\n", DEFAULT_PORT);

    while (1) {
        struct sockaddr_in client_addr;
        char ip_str[INET_ADDRSTRLEN];
        pthread_t thread;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            continue;
        }

        if (inet_ntop(AF_INET, &client_addr.sin_addr, ip_str, sizeof(ip_str)) == NULL) { // network address -> str
            perror("inet_ntop");
            close(client_fd);
            continue;
        }

        // Client allocation
        Client *client_ptr = (Client*)calloc(1, sizeof(Client));
        if (client_ptr == NULL){
            perror("Can't allocate memory for client");
            close(client_fd);
            continue;
        }
        client_ptr->fd = client_fd;
        client_ptr->addr = client_addr;
        (void)snprintf(client_ptr->nickname, sizeof(client_ptr->nickname), "New_User_%d", client_fd);
            

        if(add_client(client_ptr) < 0){ // If reached MAXIMUM_CLIENTS
            perror("add_client");
            close(client_fd);
            free(client_ptr);
            continue;
        }


        // Create thread for each client connection
        if(pthread_create(&thread, NULL, handle_client, client_ptr) != 0){
            perror("pthread_create");
            remove_client(client_ptr);
            free(client_ptr);
            close(client_fd);
            continue;
        }

        printf("Client connected: %s:%d\n", ip_str, ntohs(client_addr.sin_port));
        
        pthread_detach(thread);
    }

    close(server_fd);
    return 0;
}