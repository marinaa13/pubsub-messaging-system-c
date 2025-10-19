#ifndef _HEADERS_H
#define _HEADERS_H 1

#include "helpers.h"

#define MAX_CONTENT_LEN 1500
#define MAX_TOPIC_LEN 50
#define MAX_ID_LEN 10

#pragma pack(1)

#define TYPE_INT 0
#define TYPE_SHORT_REAL 1
#define TYPE_FLOAT 2
#define TYPE_STRING 3

#define SUBSCRIBE 0
#define SUBSCRIBE_ACK 1
#define UNSUBSCRIBE 2
#define UNSUBSCRIBE_ACK 3
#define POST 4
#define CONNECT 5
#define CONNECT_ACK 6
#define DISCONNECT 7

struct udp_message
{
  char topic[MAX_TOPIC_LEN];
  uint8_t data_type;
  char content[MAX_CONTENT_LEN];
};

struct tcp_message
{
    uint8_t type;

    // only for POST
    char udp_client_ip[INET_ADDRSTRLEN];
    uint16_t udp_client_port;
    struct udp_message message;
    
    // only for SUBSCRIBE, UNSUBSCRIBE
    char topic[MAX_TOPIC_LEN];

    // only for CONNECT, DISCONNECT
    char id[MAX_ID_LEN];
};

struct tcp_client
{
    char id[MAX_ID_LEN];
    bool is_connected;
    char ip[INET_ADDRSTRLEN];
    uint16_t port;
    int fd;
    std::vector<std::string> topics;
};

#endif
