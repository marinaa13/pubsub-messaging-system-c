#include "common.h"
#include "helpers.h"

#include <sys/socket.h>
#include <sys/types.h>

// Receive exactly len bytes from sockfd into buffer. If the connection is closed, return the number of bytes received.
// If an error occurs, print the error message and return -1.
int recv_all(int sockfd, void *buffer, size_t len) {
    size_t bytes_received = 0;
    size_t bytes_remaining = len;
    char *buff = static_cast<char*>(buffer);
    
      while(bytes_remaining) {
        ssize_t bytes = recv(sockfd, buff + bytes_received, bytes_remaining, 0);
        if (bytes < 0) {
          DIE(bytes < 0, "recv");
          return -1;
        } else if (bytes == 0) {
          // Connection closed
          break;
        }
        bytes_received += bytes;
        bytes_remaining -= bytes; 
      }
    
    return bytes_received;
  }

// Send exactly len bytes from buffer to sockfd. If the connection is closed, return the number of bytes sent.
// If an error occurs, print the error message and return -1.
int send_all(int sockfd, void *buffer, size_t len) {
    size_t bytes_sent = 0;
    size_t bytes_remaining = len;
    char *buff = static_cast<char*>(buffer);
    
      while(bytes_remaining) {
        ssize_t bytes = send(sockfd, buff + bytes_sent, bytes_remaining, 0);
        if (bytes < 0) {
          DIE(bytes < 0, "send");
          return -1;
        } else if (bytes == 0) {
          // Connection closed
          break;
        }
        bytes_sent += bytes;
        bytes_remaining -= bytes;
      }

    return bytes_sent;
  }
