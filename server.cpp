#include "common.h"
#include "headers.h"

vector<string> tokenize_by_slash(char* str) {
    vector<string> tokens;
    char* token = strtok(str, "/");
    while (token != NULL) {
        tokens.push_back(token);
        token = strtok(NULL, "/");
    }
    return tokens;
}

// Function that checks if two topics are matching including wildcards
bool topics_are_matching(const char *topic1, const char *topic2)
{
  // If the topics are the same, return true
  if (strcmp(topic1, topic2) == 0)
    return true;

  vector<string> tokens1 = tokenize_by_slash(strdup(topic1));
  vector<string> tokens2 = tokenize_by_slash(strdup(topic2));

  // Check if the tokens are matching
  size_t i1 = 0, i2 = 0;
    while (i1 < tokens1.size() && i2 < tokens2.size()) {
        const auto &t1 = tokens1[i1];
        const auto &t2 = tokens2[i2];

        if (t1 == t2 || t1 == "+") {
            // simple single‑level match
            ++i1; ++i2;
        }
        else if (t1 == "*") {
            // multi‑level wildcard
            if (i1 + 1 == tokens1.size()) {
                // trailing "*" matches everything
                return true;
            }

            // lookahead token after "*"
            const string &next = tokens1[i1 + 1];

            if (next == "+") {
                // if the lookahead is "+", and it's the last token, we're done
                if (i1 + 2 == tokens1.size()) {
                    return true;
                }
                // otherwise skip over both "*" and "+"
                const string &afterNext = tokens1[i1 + 2];
                while (i2 < tokens2.size() && tokens2[i2] != afterNext) {
                    ++i2;
                }
                if (i2 == tokens2.size()) {
                    return false;
                }
                i1 += 2;  // consumed "*" and "+"
            }
            else {
                // plain lookahead
                while (i2 < tokens2.size() && tokens2[i2] != next) {
                    ++i2;
                }
                if (i2 == tokens2.size()) {
                    return false;
                }
                ++i1;  // consumed just "*"
            }
        }
        else {
            // mismatch
            return false;
        }
    }

    // must have consumed both token lists exactly
    return i1 == tokens1.size() && i2 == tokens2.size();
}

void run_app_multi_server(int tcp_fd, int udp_fd) {
	// All the listeners will be added to the poll list
    // The first one will be the TCP listening socket
	std::vector<pollfd> poll_fds;
	pollfd tcp_fd_poll = {tcp_fd, POLLIN, 0};
	poll_fds.push_back(tcp_fd_poll);

	// The second one is for STDIN input
	pollfd stdin_fd_poll = {STDIN_FILENO, POLLIN, 0};
	poll_fds.push_back(stdin_fd_poll);

	// The third one is for the UDP listening socket,
	// the rest will be the TCP client sockets
	pollfd udp_fd_poll = {udp_fd, POLLIN, 0};
	poll_fds.push_back(udp_fd_poll);

	// Listen for incoming TCP connections
	int rc = listen(tcp_fd, SOMAXCONN);
	DIE(rc < 0, "Listen on TCP socket failed");

	// Client list
	std::vector<tcp_client> clients;

	// Run the server
	while (true) {
		// Wait for events on the sockets
		rc = poll(poll_fds.data(), poll_fds.size(), -1);
		DIE(rc < 0, "Poll failed");

		for (size_t i = 0; i < poll_fds.size(); i++) {
			if (poll_fds[i].revents & POLLIN) {   // if there is an event on the socket i
				if (poll_fds[i].fd == tcp_fd) {
					// New TCP connection request on the listening socket
					sockaddr_in client_addr;
					socklen_t client_len = sizeof(client_addr);
					int newsockfd = accept(tcp_fd, ( sockaddr *)&client_addr, &client_len);
					DIE(newsockfd < 0, "Accept TCP client failed");

					// Get the client ID from the socket
					tcp_message message;
					rc = recv_all(newsockfd, &message, sizeof(message));
					DIE(rc < 0, "Receive client ID failed");

					// Get the client IP and port
					char tcp_client_ip[INET_ADDRSTRLEN];
					inet_ntop(AF_INET, &client_addr.sin_addr, tcp_client_ip, INET_ADDRSTRLEN);
					uint16_t tcp_client_port = ntohs(client_addr.sin_port);
			
					// Check that the message is a CONNECT message
					if (message.type != CONNECT)
					{
					  close(newsockfd);
					  continue;
					}
			
					// Check if the client ID is already in use
					bool found = false;
					tcp_client *client_found = NULL;
					for (auto client : clients) {
					  	if (strcmp(client.id, message.id) == 0) {
							found = true;
							client_found = &client;
							break;
					  	}
					}
			
					// If the client ID is already in use, print "Client <ID> already in use"
					if (found) {
						if (client_found->is_connected) {
							fprintf(stdout, "Client %s already connected.\n", message.id);
				
							// Send a message to the client that the ID is already in use
							tcp_message response;
							response.type = DISCONNECT;
							rc = send_all(newsockfd, &response, sizeof(response));
							DIE(rc < 0, "Send DISCONNECT message failed");
					
							close(newsockfd);
							continue;
						} else {
							// Connect the client again
							for (auto &client : clients) {
								if (strcmp(client.id, message.id) == 0) {
									client.is_connected = true;
									break;
								}
							}
			
							// Update the client's socket, IP and port
							client_found->fd = newsockfd;
							strcpy(client_found->ip, tcp_client_ip);
							client_found->port = tcp_client_port;
						}
					} else {
						// Create a new client
						tcp_client new_client;
						new_client.is_connected = true;
						new_client.port = tcp_client_port;
						new_client.fd = newsockfd;
						strcpy(new_client.ip, tcp_client_ip);
						strncpy(new_client.id, message.id, MAX_ID_LEN);
				
						// Add the new client to the list of clients
						clients.push_back(new_client);
					}
			
					// Set NO_DELAY option
					int flag = 1;
					rc = setsockopt(newsockfd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(int));
			
					// Add the new socket to the set
					pollfd new_tcp_fd_poll = {newsockfd, POLLIN, 0};
					poll_fds.push_back(new_tcp_fd_poll);
								
					// Send a CONNECT_ACK message to the client
					tcp_message response;
					response.type = CONNECT_ACK;
					rc = send_all(newsockfd, &response, sizeof(response));
					DIE(rc < 0, "Send CONNECT_ACK message failed");
			
					fprintf(stdout, "New client %s connected from %s:%hu.\n", message.id, tcp_client_ip, tcp_client_port);
				} else if (poll_fds[i].fd == STDIN_FILENO) {
					// Input from STDIN = Exit command
					char buffer[256];
					memset(buffer, 0, sizeof(buffer));
					fgets(buffer, sizeof(buffer), stdin);

					if (strncmp(buffer, "exit", 4) == 0) {
						// Close all the sockets and send a DISCONNECT message to the clients
						for (auto client : clients) {
							if (client.is_connected) {
								tcp_message message;
								message.type = DISCONNECT;
								rc = send_all(client.fd, &message, sizeof(message));
								DIE(rc < 0, "Send DISCONNECT message failed");

								close(client.fd);
							}
						}
						return;
					} else {
						fprintf(stderr, "Unknown command: %s", buffer);
					}
				} else if (poll_fds[i].fd == udp_fd) {
					// New UDP message from a publisher
					udp_message message;
					memset(&message, 0, sizeof(message));
					sockaddr_in udp_client_addr;
					socklen_t udp_client_len = sizeof(udp_client_addr);

					// Get the UDP client IP and port
					char udp_client_ip[INET_ADDRSTRLEN];
					inet_ntop(AF_INET, &udp_client_addr.sin_addr, udp_client_ip, INET_ADDRSTRLEN);
					uint16_t udp_client_port = ntohs(udp_client_addr.sin_port);
			
					// Receive the message from the UDP client
					rc = recvfrom(udp_fd, &message, sizeof(message), 0, (sockaddr *)&udp_client_addr, &udp_client_len);
					DIE(rc < 0, "Receive UDP message failed");
			
					// Find the clients that are subscribed to a matching topic
					for (auto client : clients) {
					  	if (client.is_connected) {
							for (auto topic : client.topics) {
								if (topics_are_matching(topic.c_str(), message.topic)) {
									// Send the message to the TCP client
									tcp_message response;
									response.type = POST;
									strcpy(response.udp_client_ip, udp_client_ip);
									response.udp_client_port = udp_client_port;
									memcpy(&response.message, &message, sizeof(message));
									rc = send_all(client.fd, &response, sizeof(response));
									DIE(rc < 0, "Send POST message failed");
						
									// Send a message only one time to a client
									break;
								}
							}
						}
					}
				} else {
					// Receive a message from an TCP client - subscribe, unsubscribe or disconnect
					tcp_message message;
					rc = recv_all(poll_fds[i].fd, &message, sizeof(message));
					DIE(rc < 0, "Receive message from client ERROR");

					if (message.type == DISCONNECT) {
						// Mark the client as disconnected
						for (auto &client : clients) {
							if (strcmp(client.id, message.id) == 0) {
								client.is_connected = false;
								break;
							}
						}

						// Remove the client's socket from the set & close the socket
						close(poll_fds[i].fd);
						poll_fds.erase(poll_fds.begin() + i);
						i--;

						fprintf(stdout, "Client %s disconnected.\n", message.id);
					} else if (message.type == SUBSCRIBE) {
						// Add the topic to the list of topics of the client
						for (auto &client : clients) {
							if (strncmp(client.id, message.id, MAX_ID_LEN) == 0) {
								string topic(message.topic, MAX_TOPIC_LEN);
								client.topics.push_back(topic);
								break;
							}
						}

						// Send a message to the client that it subscribed to the topic
						tcp_message response;
						response.type = SUBSCRIBE_ACK;
						strncpy(response.topic, message.topic, MAX_TOPIC_LEN);
						rc = send_all(poll_fds[i].fd, &response, sizeof(response));
						DIE(rc < 0, "Send SUBSCRIBE_ACK message failed");
					} else if (message.type == UNSUBSCRIBE) {
						// Remove the topic from the list of topics of the client
						for (auto &client : clients) {
							if (strcmp(client.id, message.id) == 0) {
								string topic(message.topic, MAX_TOPIC_LEN);
								client.topics.erase(remove(client.topics.begin(), client.topics.end(), topic), client.topics.end());
								break;
							}
						}

						// Send a message to the client that it unsubscribed from the topic
						tcp_message response;
						response.type = UNSUBSCRIBE_ACK;
						strncpy(response.topic, message.topic, MAX_TOPIC_LEN);
						rc = send_all(poll_fds[i].fd, &response, sizeof(response));
						DIE(rc < 0, "Send UNSUBSCRIBE_ACK message failed");
					} else {
						fprintf(stderr, "Invalid operation code.\n");
					}
				}
			}	
		}
	}
}

int main(int argc, char *argv[])
{
  // Disable buffering for stdout and stderr
  setvbuf(stdout, NULL, _IONBF, BUFSIZ);
  setvbuf(stderr, NULL, _IONBF, BUFSIZ);

  // Check the input arguments
  if (argc != 2) {
    printf("\n Usage: %s <port_dorit>\n", argv[0]);
    return 1;
  }

  // Get the port number from the command line arguments
  // If the port number is lower than 1024, it should be run as root => we reject it
  uint16_t port;
  int rc = sscanf(argv[1], "%hu", &port);
  DIE(rc != 1, "Given port is invalid");
  DIE(port < 1024, "Port number must be >= 1024");

  // Configure the server address
  sockaddr_in serv_addr;
  socklen_t socket_len = sizeof(serv_addr);

  memset(&serv_addr, 0, socket_len);
  serv_addr.sin_family = AF_INET;             // IPv4
  serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);  // Accept connections from any address  // poate e doar INADDR_ANY  
  serv_addr.sin_port = htons(port);

  // Get a TCP socket for receiving connections
  const int tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
  DIE(tcp_fd < 0, "TCP socket creation failed");

  // Disable Nagle's algorithm
  int flag = 1;
  rc = setsockopt(tcp_fd, IPPROTO_TCP, TCP_NODELAY, (char *)&flag, sizeof(int));
  DIE(rc < 0, "Nagle's algorithm disable failed");

  // Make the socket address reusable, so we don't get an error if we run it consecutively quickly
  const int enable = 1;
  rc = setsockopt(tcp_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));
  DIE(rc < 0, "TCP socket make reusable failed");

  // Bind the socket to the given port
  rc = bind(tcp_fd, (const struct sockaddr *)&serv_addr, sizeof(serv_addr));
  DIE(rc < 0, "TCP socket bind failed");

  // Get a UDP socket for receiving messages from publishers
  const int udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
  DIE(udp_fd < 0, "UDP socket creation failed");
  
  // Make the socket address reusable, so we don't get an error if we run it consecutively quickly
  rc = setsockopt(udp_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));
  DIE(rc < 0, "UDP socket make reusable failed");

  // Bind the socket to the given port
  rc = bind(udp_fd, (const struct sockaddr *)&serv_addr, sizeof(serv_addr));
  DIE(rc < 0, "UDP socket bind failed");

  // Run the server
  run_app_multi_server(tcp_fd, udp_fd);

  // Clean up
  close(udp_fd);
  close(tcp_fd);

  return 0;
}
