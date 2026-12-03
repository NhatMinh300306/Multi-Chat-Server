#ifndef COMMON_H
#define COMMON_H

#define DEFAULT_PORT 9000
#define BUF_SIZE 1024
#define BACKLOG 16
#define MAXIMUM_CLIENTS 10

struct Client{
    int fd;
    struct sockaddr_in addr;
};

typedef struct Client Client;


#endif
