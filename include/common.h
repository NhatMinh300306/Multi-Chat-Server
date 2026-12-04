#ifndef COMMON_H
#define COMMON_H

#define DEFAULT_PORT 9000
#define BUF_SIZE 1024
#define BACKLOG 16
#define MAXIMUM_CLIENTS 10
#define NAME_LENGTH 32

struct Client{
    int fd;
    struct sockaddr_in addr;
    char nickname[NAME_LENGTH];

};

typedef struct Client Client;


#endif
