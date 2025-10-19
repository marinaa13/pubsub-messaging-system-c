#include "common.h"
#include "headers.h"

// Function that parses the signed int value from the content
int parse_signed_int(const char *buffer) {
    // First byte = sign (0 = positive, 1 = negative)
    int8_t raw_sign = (int8_t)buffer[0];

    // Next 4 bytes are a network‑order unsigned integer => convert to host byte order
    uint32_t network_value;
    memcpy(&network_value, buffer + 1, sizeof(network_value));
    uint32_t host_value = ntohl(network_value);

    // Apply sign and return as signed int
    if (raw_sign == 0) {
        return (int)host_value;
    } else {
        return -((int)host_value);
    }
}

// Function that gets the short real value from the content
float parse_short_real(const char *buffer) {
    // First two bytes are a big‑endian unsigned integer (value × 100)
    // => convert to host byte order
    uint16_t network_value;
    memcpy(&network_value, buffer, sizeof(network_value));
    uint16_t host_value = ntohs(network_value);

    // Scale down by 100 to get the real value
    return (float)host_value / 100.0f;
}

// Function that gets the float value from the content
float parse_float(const char *buffer) {
    // First byte encodes sign
    int8_t raw_sign = (int8_t)buffer[0];

    // Next 4 bytes are a big‑endian unsigned integer (the mantissa)
    uint32_t network_mantissa;
    memcpy(&network_mantissa, buffer + 1, sizeof(network_mantissa));
    uint32_t host_mantissa = ntohl(network_mantissa);

    // Following byte is the exponent (power of 10)
    int8_t exponent = (int8_t)buffer[1 + sizeof(network_mantissa)];

    // Convert mantissa into the real value by dividing by 10^exponent
    float value = host_mantissa / powf(10.0f, exponent);

    // Apply sign and return
    if (raw_sign == 0) {
        return value;
    } else {
        return -value;
    }
}

// Function that parses the response from the server
void parse_response(tcp_message response)
{
    // Print the message received from the server
    // FORMAT: "<TOPIC> - <TIP_DATE> - <VALOARE_MESAJ>"
    switch (response.message.data_type)
    {
        case TYPE_INT: {
            int v = parse_signed_int(response.message.content);
            printf("%s:%u - %s - INT - %d\n",
                response.udp_client_ip, response.udp_client_port, response.message.topic, v);
            fflush(stdout);
            break;
        }
        case TYPE_SHORT_REAL: {
            float x = parse_short_real(response.message.content);
            printf("%s:%u - %s - SHORT_REAL - %.2f\n",
                response.udp_client_ip, response.udp_client_port, response.message.topic, x);
            fflush(stdout);
            break;
        }
        case TYPE_FLOAT: {
            float y = parse_float(response.message.content);
            printf("%s:%u - %s - FLOAT - %.4f\n", 
                response.udp_client_ip, response.udp_client_port, response.message.topic, y);
            fflush(stdout);
            break;
        }
        case TYPE_STRING: {
            printf("%s:%u - %s - STRING - %s\n",
                response.udp_client_ip, response.udp_client_port, response.message.topic, response.message.content);
            fflush(stdout);
            break;
        }   
        default: {
            fprintf(stderr, "Invalid message type.\n");
            fflush(stdout);
            break;
        }
    }
}

void run_client(int tcp_fd, char *client_id)
{
    // Poll the TCP socket for incoming messages and the STDIN for input
    // The first one will be the TCP socket
    std::vector<pollfd> poll_fds;
    pollfd tcp_fd_poll = {tcp_fd, POLLIN, 0};
    poll_fds.push_back(tcp_fd_poll);

    // The second one is for STDIN input
    pollfd stdin_fd_poll = {STDIN_FILENO, POLLIN, 0};
    poll_fds.push_back(stdin_fd_poll);

    // Run the client
    while (true) {
        // Wait for events on the sockets
        int rc = poll(poll_fds.data(), poll_fds.size(), -1);
        DIE(rc < 0, "Poll failed");

        for (size_t i = 0; i < poll_fds.size(); i++) {
            // Check if one socket is active
            if (poll_fds[i].revents & POLLIN) {
                if (poll_fds[i].fd == stdin_fd_poll.fd) {
                    // Input from STDIN = Subscribe, Unsubscribe or Exit
                    char buffer[BUFLEN];
                    memset(buffer, 0, BUFLEN);

                    // Read the input
                    rc = read(STDIN_FILENO, buffer, BUFLEN);
                    DIE(rc < 0, "Read command failed");

                    // Check the command
                    if (strncmp(buffer, "exit", 4) == 0) {
                        // Send a message to the server to disconnect
                        tcp_message message;
                        message.type = DISCONNECT;
                        strcpy(message.id, client_id);
                        rc = send_all(tcp_fd, &message, sizeof(message));
                        DIE(rc < 0, "Send disconnect message failed");
                        return;
                    }
                    else if (strncmp(buffer, "subscribe", 9) == 0) {
                        // Send a message to the server to subscribe to a topic
                        tcp_message message;
                        memset(&message, 0, sizeof(message));
                        message.type = SUBSCRIBE;

                        char *command = strtok(buffer, " ");
                        char *topic = strtok(NULL, " ");

                        // Erase the '\n' from the token
                        topic[strlen(topic) - 1] = '\0';
                        strncpy(message.topic, topic, MAX_TOPIC_LEN);
                        
                        strncpy(message.id, client_id, MAX_ID_LEN);
                        rc = send_all(tcp_fd, &message, sizeof(message));
                        DIE(rc < 0, "Send subscribe message failed");
                    }
                    else if (strncmp(buffer, "unsubscribe", 11) == 0) {
                        // Send a message to the server to unsubscribe from a topic
                        tcp_message message;
                        memset(&message, 0, sizeof(message));
                        message.type = UNSUBSCRIBE;

                        char *command = strtok(buffer, " ");
                        char *topic = strtok(NULL, " ");

                        // Erase the '\n' from the token
                        topic[strlen(topic) - 1] = '\0';
                        strncpy(message.topic, topic, MAX_TOPIC_LEN);
                        strncpy(message.id, client_id, MAX_ID_LEN);
                        rc = send_all(tcp_fd, &message, sizeof(message));
                        DIE(rc < 0, "Send unsubscribe message failed");
                    }
                    else {
                        fprintf(stderr, "Invalid command.\n");
                    }
                } else if (poll_fds[i].fd == tcp_fd) {
                    // Receive the message/response from the server
                    tcp_message response;
                    rc = recv_all(tcp_fd, &response, sizeof(response));
                    DIE(rc < 0, "recv_all");

                    // Check the response code
                    switch (response.type)
                    {
                    case SUBSCRIBE_ACK:
                        printf("Subscribed to topic %s\n", response.topic);
                        fflush(stdout);
                        break;
                    case UNSUBSCRIBE_ACK:
                        printf("Unsubscribed from topic %s\n", response.topic);
                        fflush(stdout);
                        break;
                    case DISCONNECT:
                        fprintf(stderr, "Disconnected from server.\n");
                        return;
                    case POST:
                        parse_response(response);
                        break;
                    default:
                        fprintf(stderr, "Invalid response code.\n");
                        break;
                    }
                }
            }
        }
    }
}

int main(int argc, char *argv[]) {
    // Disable buffering for stdout and stderr
    setbuf(stdout, NULL);
    setbuf(stderr, NULL);
    
    // Check the input arguments
    if (argc != 4) {
        printf("\n Usage: %s <ID_CLIENT> <IP_SERVER> <PORT_SERVER>\n", argv[0]);
        return 1;
    }

    // Get the port number from the command line arguments
    // If the port number is lower than 1024, it should be run as root => we reject it
    uint16_t port;
    int rc = sscanf(argv[3], "%hu", &port);
    DIE(rc != 1, "Given port is invalid");
    DIE(port < 1024, "Port number must be >= 1024");

    // Configure the server address
    sockaddr_in serv_addr;
    socklen_t socket_len = sizeof(serv_addr);

    memset(&serv_addr, 0, socket_len);
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    rc = inet_pton(AF_INET, argv[2], &serv_addr.sin_addr.s_addr);
    DIE(rc <= 0, "inet_pton failed");

    // Get a TCP socket for connecting to the server
    const int tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    DIE(tcp_fd < 0, "TCP socket creation failed");

    // Make the socket address reusable, so we don't get an error if we run it consecutively quickly
    const int enable = 1;
    rc = setsockopt(tcp_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));
    DIE(rc < 0, "TCP socket make reusable failed");

    // Connect the socket to the server address
    rc = connect(tcp_fd, (const struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "TCP socket connect failed");

    // Send a message containing the client_id to the server
    tcp_message message;
    strcpy(message.id, argv[1]);
    message.type = CONNECT;
    
    rc = send_all(tcp_fd, &message, sizeof(message));

    // Receive the response from the server
    tcp_message response;
    rc = recv_all(tcp_fd, &response, sizeof(response));

    // If the response is DISCONNECT => client already in use
    if (response.type == DISCONNECT)
    {
        fprintf(stderr, "Client %s already in use.\n", argv[1]);
        close(tcp_fd);
        return 1;
    }

    // Run the client
    run_client(tcp_fd, argv[1]);

    // Close the socket
    close(tcp_fd);

    return 0;
}
