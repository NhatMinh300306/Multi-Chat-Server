#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <pthread.h>
#include <ctype.h>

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

static int send_all(int fd, const char *buf, size_t buf_len) {
    size_t total = 0;
    while (total < buf_len) {
        ssize_t n = send(fd, buf + total, buf_len - total, 0);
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

// Send message to others clients and server
static void broadcast_message(const char *msg, size_t msg_len, int except_fd){
    int targets_fd[MAXIMUM_CLIENTS];
    int i;
    int count = 0;

    pthread_mutex_lock(&mutex_client);

    for(i = 0; i < MAXIMUM_CLIENTS; i++){
        if (client_arr[i] == NULL || client_arr[i]->fd == except_fd){
            continue;
        }
        targets_fd[count++] = client_arr[i]->fd;
    }
    pthread_mutex_unlock(&mutex_client);

    for(i = 0; i < count; i++){
        if(send_all(targets_fd[i], msg, msg_len)){
            perror("broadcast_sendall");
        }
    }
}

static int is_valid_nickname(const char *nickname){
    int len = strlen(nickname);
    if (len == 0){
        printf("Invalid Name\n");
        return 0;
    }

    if (len > NAME_LENGTH - 1){
        printf("Name too long");
        return 0;
    }

    for(int i = 0; i < len; i++){
        unsigned char c = (unsigned char)nickname[i];

        if (!isalnum(c)){
            printf("There must not be a space in your name");
            return 0;
        }
    }

    return 1; // Success - In 'is_...' functice, return 1 means "success", 0 means "error";
}

static int set_client_nickname(Client *client_ptr, const char *new_nickname, char *old_nickname, size_t old_nickname_len){
    pthread_mutex_lock(&mutex_client);
    for(int i = 0; i < MAXIMUM_CLIENTS - 1; i++){
        if (client_arr[i] == NULL || client_arr[i] == client_ptr){
            continue;
        }

        if (strcmp(client_arr[i]->nickname, new_nickname) == 0){
            pthread_mutex_unlock(&mutex_client);
            printf("Same name already exists\n");
            return -1; // Failed
        }
    }


    // Save old name -> inform other clients and server
    if (old_nickname != NULL && old_nickname_len > 0){
        (void)snprintf(old_nickname, old_nickname_len, "%s", client_ptr->nickname);
    }

    // Changing name
    int check = snprintf(client_ptr->nickname, sizeof(client_ptr->nickname), "%s", new_nickname);

    if (check < 0 || (size_t)check > sizeof(client_ptr->nickname)){
        perror("Error changing name");
        pthread_mutex_unlock(&mutex_client);
        return -1;
    }

    pthread_mutex_unlock(&mutex_client);
    return 0;
}

static void cmd_nick(Client *client_ptr, uint16_t client_port, const char *cmd) {
    if (strcmp(cmd, "/nick") == 0) {
        const char *usage = "* Usage: /nick <name>\n";
        (void)send_all(client_ptr->fd, usage, strlen(usage));
        return;
    }

    const char *new_nickname = cmd + 6;
    if (!is_valid_nickname(new_nickname)) {
        const char *err = "* Invalid usage name\n";
        (void)send_all(client_ptr->fd, err, strlen(err));
        return;
    }

    char old_nickname[NAME_LENGTH];
    if (set_client_nickname(client_ptr, new_nickname, old_nickname, sizeof(old_nickname)) < 0) {
        const char *err = "* Can't change to this name\n";
        (void)send_all(client_ptr->fd, err, strlen(err));
        return;
    }

    // When successfully changed name -> inform
    printf("Port - %u changed name from %s to %s\n", client_port, old_nickname, new_nickname);

    if (strcmp(old_nickname, new_nickname) != 0) {
        char notice[NAME_LENGTH * 2 + 64];
        int notice_len = snprintf(notice, sizeof(notice),
                                  "* %s is now known as %s\n",
                                  old_nickname, new_nickname);
        if (notice_len > 0) {
            size_t send_len = (size_t)notice_len;
            if (send_len >= sizeof(notice)) {
                send_len = sizeof(notice) - 1;
            }
            broadcast_message(notice, send_len, client_ptr->fd);
        }
    }

    char ok_msg[NAME_LENGTH + 32];
    int ok_len = snprintf(ok_msg, sizeof(ok_msg), "* Nickname changed to %s\n", new_nickname);
    if (ok_len > 0) {
        size_t send_len = (size_t)ok_len;
        if (send_len >= sizeof(ok_msg)) {
            send_len = sizeof(ok_msg) - 1;
        }
        (void)send_all(client_ptr->fd, ok_msg, send_len);
    }
}

static void cmd_msg(Client *client_ptr, uint16_t client_port, const char *cmd){
  const char  *usage = "* Usage: /msg <name> <message>\n";

  if (strcmp(cmd, "/msg") == 0){
    (void)send_all(client_ptr->fd, usage, strlen(usage));
    return;
  }

  const char *dst_client_nickname = cmd + 5;
  while (*dst_client_nickname == ' '){
    dst_client_nickname++;
  }

  // "/msg   " or "msg <name>"
  const char *message = strchr(dst_client_nickname, ' ');
  if (message == NULL){
    (void)send_all(client_ptr->fd, usage, strlen(usage));
    return;
  }

  // Name too long
  size_t check_len = (size_t)(message - dst_client_nickname);
  if (check_len == 0 || check_len >= NAME_LENGTH){
    const char *err = "* Name too long\n";
    (void)send_all(client_ptr->fd, err, strlen(err));
    return;
  }

  char target_nickname[NAME_LENGTH];
  memcpy(target_nickname, dst_client_nickname, check_len);
  target_nickname[check_len] = '\0';


  // "/msg <name>    "
  const char *message_start = message + 1;
  while(*message_start == ' '){
    message_start++;
  }

  if (*message_start == '\0'){
    (void)send_all(client_ptr->fd, usage, strlen(usage));
    return;
  }

  // Determine nickname of the send_len
  char sender_nickname[NAME_LENGTH];
  int target_fd = -1;

  pthread_mutex_lock(&mutex_client);
  (void)snprintf(sender_nickname, sizeof(sender_nickname), "%s", client_ptr->nickname);
  for(int i = 0; i < MAXIMUM_CLIENTS; i++){
    if(client_arr[i] == NULL){
      continue;
    }

    if(strcmp(client_arr[i]->nickname, target_nickname) == 0){
      target_fd = client_arr[i]->fd;
      break;
    }
  }
  pthread_mutex_unlock(&mutex_client);

  if (target_fd < 0){
    const char *err = "* The user you want to send message to doesn't exists\n";
    (void)send_all(client_ptr->fd, err, strlen(err));
    return;
  }

  // Send message to yourself
  if (target_fd == client_ptr->fd){
    const char *err = "* You can't message yourself\n";
    (void)send_all(client_ptr->fd, err, strlen(err));
    return;
  }

  char out_msg[NAME_LENGTH + BUF_SIZE + 32];
  int out_len = snprintf(out_msg, sizeof(out_msg), "[%s -> you] %s\n", sender_nickname, message_start);
  if (out_len > 0){
    size_t send_len = (size_t)out_len;
    if (send_len > sizeof(out_msg)){
      send_len = sizeof(out_msg) - 1;
    }
    if (send_all(target_fd, out_msg, send_len) < 0){
      const char *err = "* Can't send message\n";
      (void)send_all(client_ptr->fd, err, strlen(err));
      return;
    }
  }

  printf("[%s - port: %u] private msg -> [%s]: %s\n", sender_nickname, client_port, target_nickname, message_start);
}

static void cmd_list(Client *client_ptr, uint16_t client_port, const char *cmd){
    const char *usage = "* Usage: /list\n";

    if(strcmp(cmd, "/list") != 0){
        (void)send_all(client_ptr->fd, usage, strlen(usage));
        return;
    }

    char caller_nickname[NAME_LENGTH];
    char online_client[MAXIMUM_CLIENTS][NAME_LENGTH];
    int count = 0;

    pthread_mutex_lock(&mutex_client);
    (void)snprintf(caller_nickname, sizeof(caller_nickname), "%s", client_ptr->nickname);

    for(int i = 0; i < MAXIMUM_CLIENTS; i++){
        if(client_arr[i] == NULL){
            continue;
        }

        (void)snprintf(online_client[count], sizeof(online_client[count]), "%s", client_arr[i]->nickname);
        count++;
    }
    pthread_mutex_unlock(&mutex_client);

    for(int i = 0; i < count; i++){
        (void)send_all(client_ptr->fd, online_client[i], strlen(online_client[i]));
        (void)send_all(client_ptr->fd, "\n", strlen("\n"));
    }

    printf("[%s - port: %u] listed all online clients\n", caller_nickname, client_port);
}

static int cmd_quit(Client *client_ptr, uint16_t client_port, const char *cmd){
    const char *usage = "* Usage: /quit\n";

    const char *bye_client = "* See you again!\n";

    if (strcmp(cmd, "/quit") != 0){
        (void)send_all(client_ptr->fd, usage, strlen(usage));
        return 0;
    }

    char bye_client_nickname[NAME_LENGTH];

    pthread_mutex_lock(&mutex_client);
    (void)snprintf(bye_client_nickname, sizeof(bye_client_nickname), "%s", client_ptr->nickname);
    pthread_mutex_unlock(&mutex_client);

    (void)send_all(client_ptr->fd, bye_client, strlen(bye_client));

    printf("[%s - port: %u] Left the server\n", bye_client_nickname, client_port);
    return 1;
}

static int handle_line(Client *client_ptr, uint16_t client_port, const char *line, size_t line_len){
    // Changing name
    if (strcmp(line, "/nick") == 0 || strncmp(line, "/nick ", 6) == 0){
        cmd_nick(client_ptr, client_port, line);
        return 0;
    }

    if (strcmp(line, "/msg") == 0 || strncmp(line, "/msg ", 5) == 0){
        cmd_msg(client_ptr, client_port, line);
        return 0;
    }

    if (strcmp(line, "/list") == 0 || strncmp(line, "/list ", 6) == 0){
        cmd_list(client_ptr, client_port, line);
        return 0;
    }

    if (strcmp(line, "/quit") == 0 || strncmp(line, "/quit ", 6) == 0){
        return cmd_quit(client_ptr, client_port, line);
    }
    // Normal message
    char nick[NAME_LENGTH];

    pthread_mutex_lock(&mutex_client);
    (void)snprintf(nick, sizeof(nick), "%s", client_ptr->nickname);
    pthread_mutex_unlock(&mutex_client);

    printf("[%s - port: %u] Server received: %.*s\n", nick, client_port, (int)line_len, line);

    char broadcast_msg[NAME_LENGTH + BUF_SIZE + 16];
    int msg_len = snprintf(broadcast_msg, sizeof(broadcast_msg), "[%s] %.*s\n", nick, (int)line_len, line);


    // Doan nay can doc lai
    if (msg_len > 0){
        size_t send_len = (size_t)msg_len;
        if (send_len >= sizeof(broadcast_msg)) {
            send_len = sizeof(broadcast_msg) - 1;
        }
        broadcast_message(broadcast_msg, send_len, client_ptr->fd);
    }

    return 0;
}

static void *handle_client(void* client_args) {
    Client * client_ptr = (Client*)client_args;
    int client_fd = client_ptr->fd;
    in_port_t client_port = client_ptr->addr.sin_port;
    client_port = ntohs((uint16_t)client_port);

    char recv_buf[BUF_SIZE];
    size_t used = 0;
    int dropping_long_line = 0;

    int should_quit = 0;
    // Phan tich lai doan nay
    while (1) {
        ssize_t n = recv(client_fd, recv_buf + used, sizeof(recv_buf) - used, 0);
        if (n == 0){
            printf("Client disconnected\n");
            break;
        }

        if (n < 0){
            if (errno == EINTR){
                continue;
            }
            perror("recv");
            break;
        }

        used += (size_t)n;

        while (1) {
            char *nl = memchr(recv_buf, '\n', used);
            if (nl == NULL) {
                if (used == sizeof(recv_buf)) {
                    if (!dropping_long_line) {
                        const char *err = "* Error: message too long\n";
                        (void)send_all(client_fd, err, strlen(err));
                        dropping_long_line = 1;
                    }
                    used = 0;
                }
                break;
            }

            size_t line_len = (size_t)(nl - recv_buf);
            size_t consumed = line_len + 1;

            if (dropping_long_line) {
                dropping_long_line = 0;
            } else {

                size_t clean_len = line_len;
                if (clean_len > 0 && recv_buf[clean_len - 1] == '\r') {
                    clean_len--;
                }


                if (clean_len > 0) {
                    recv_buf[clean_len] = '\0';
                    if (handle_line(client_ptr, client_port, recv_buf, clean_len) == 1){
                        break;
                        should_quit = 1;
                    };
                }
                if (should_quit == 1) break;
            }

            size_t remaining = used - consumed;
            if (remaining > 0) {
                memmove(recv_buf, recv_buf + consumed, remaining);
            }
            used = remaining;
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
